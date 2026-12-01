#include "NoteProcessor.h"
#include "Scales.h"

namespace ayx::music
{
    void NoteProcessor::prepare (double sampleRate) { sr = sampleRate; reset(); }

    void NoteProcessor::reset()
    {
        now = 0;
        numPending = 0;
        outCount.fill (0);
        refCount.fill (0);
        lastOn.fill (-1);
    }

    void NoteProcessor::schedule (std::int64_t time, int note, float vel, bool on) noexcept
    {
        if (numPending >= static_cast<int> (pending.size())) return;      // voll: lieber eine Note verlieren als Speicher anfordern
        pending[static_cast<size_t> (numPending++)] = { time, note, vel, on };
    }

    void NoteProcessor::inputOn (std::int64_t t, int note, float vel, const Settings& s) noexcept
    {
        if (outCount[static_cast<size_t> (note)] > 0) inputOff (t, note);       // Taste doppelt gedrückt: erst lösen

        int notes[8];
        int n = 1;
        const int base = s.scaleOn ? snap (note, s.root, s.scaleType) : note;
        if (s.chord > 0) n = chordNotes (s.chord, base, s.scaleOn, s.root, s.scaleType, notes);
        else notes[0] = base;

        const double strumSamples = static_cast<double> (s.strumMs) * 0.001 * sr;
        auto& list = outNotes[static_cast<size_t> (note)];
        int stored = 0;
        for (int k = 0; k < n && k < 8; ++k)
        {
            const int o = notes[k];
            if (o < 0 || o > 127) continue;
            double delay = strumSamples * k;
            float v = vel;
            if (s.humanize > 0.f)
            {
                delay += static_cast<double> (s.humanize * 0.018f * rng.uni()) * sr;     // bis 18 ms später
                v = std::clamp (v * (1.f + 0.25f * s.humanize * rng.bi()), 0.02f, 1.f);
            }
            const auto when = t + static_cast<std::int64_t> (delay);
            schedule (when, o, v, true);
            lastOn[static_cast<size_t> (o)] = std::max (lastOn[static_cast<size_t> (o)], when);
            list[static_cast<size_t> (stored++)] = o;
        }
        outCount[static_cast<size_t> (note)] = stored;
    }

    void NoteProcessor::inputOff (std::int64_t t, int note) noexcept
    {
        auto& list = outNotes[static_cast<size_t> (note)];
        for (int k = 0; k < outCount[static_cast<size_t> (note)]; ++k)
        {
            const int o = list[static_cast<size_t> (k)];
            schedule (std::max (t, lastOn[static_cast<size_t> (o)] + 1), o, 0.f, false);   // nie vor dem eigenen Note-On
        }
        outCount[static_cast<size_t> (note)] = 0;
    }

    void NoteProcessor::panic (juce::MidiBuffer& out, int pos) noexcept
    {
        numPending = 0;
        for (int i = 0; i < 128; ++i)
        {
            if (refCount[static_cast<size_t> (i)] > 0) out.addEvent (juce::MidiMessage::noteOff (1, i), pos);
            refCount[static_cast<size_t> (i)] = 0;
            outCount[static_cast<size_t> (i)] = 0;
        }
    }

    void NoteProcessor::process (const juce::MidiBuffer& in, juce::MidiBuffer& out, int numSamples, const Settings& s) noexcept
    {
        out.clear();
        for (const auto m : in)
        {
            const auto msg = m.getMessage();
            const int pos = std::clamp (m.samplePosition, 0, std::max (0, numSamples - 1));
            const auto t = now + pos;
            if (msg.isNoteOn()) inputOn (t, msg.getNoteNumber(), msg.getFloatVelocity(), s);
            else if (msg.isNoteOff()) inputOff (t, msg.getNoteNumber());
            else if (msg.isAllNotesOff() || msg.isAllSoundOff())
            {
                panic (out, pos);
                out.addEvent (msg, pos);
            }
            else out.addEvent (msg, pos);
        }

        // fällige Noten ausgeben (in zeitlicher Reihenfolge)
        const auto end = now + numSamples;
        for (;;)
        {
            int best = -1;
            for (int i = 0; i < numPending; ++i)
                if (pending[static_cast<size_t> (i)].time < end && (best < 0 || pending[static_cast<size_t> (i)].time < pending[static_cast<size_t> (best)].time))
                    best = i;
            if (best < 0) break;
            const auto p = pending[static_cast<size_t> (best)];
            pending[static_cast<size_t> (best)] = pending[static_cast<size_t> (--numPending)];
            const int pos = static_cast<int> (std::max<std::int64_t> (0, p.time - now));
            auto& rc = refCount[static_cast<size_t> (p.note)];
            if (p.on)
            {
                ++rc;
                out.addEvent (juce::MidiMessage::noteOn (1, p.note, std::max (0.01f, p.vel)), pos);
            }
            else if (rc > 0 && --rc == 0)
                out.addEvent (juce::MidiMessage::noteOff (1, p.note), pos);
        }
        now = end;
    }
}
