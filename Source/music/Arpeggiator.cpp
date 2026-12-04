#include "Arpeggiator.h"

#include <algorithm>
#include <cmath>

namespace ayx::music
{
    void Arpeggiator::reset() noexcept
    {
        numHeld = 0; orderCounter = 0; wasOn = false;
        step = 0; samplesToStep = 0.0; current = -1; offIn = -1.0;
    }

    void Arpeggiator::addHeld (int note, float vel) noexcept
    {
        for (int i = 0; i < numHeld; ++i)
            if (held[static_cast<size_t> (i)].note == note) { held[static_cast<size_t> (i)].vel = vel; return; }
        if (numHeld >= static_cast<int> (held.size())) return;
        held[static_cast<size_t> (numHeld++)] = { note, vel, orderCounter++ };
        lastVel = vel;
    }

    void Arpeggiator::removeHeld (int note) noexcept
    {
        for (int i = 0; i < numHeld; ++i)
            if (held[static_cast<size_t> (i)].note == note)
            {
                for (int j = i; j < numHeld - 1; ++j) held[static_cast<size_t> (j)] = held[static_cast<size_t> (j + 1)];
                --numHeld;
                return;
            }
    }

    int Arpeggiator::sequenceLength (const Settings& s) const noexcept
    {
        const int n = numHeld * std::clamp (s.octaves, 1, 3);
        if (s.mode == UpDown) return n > 1 ? 2 * n - 2 : n;
        return n;
    }

    int Arpeggiator::noteAt (int index, const Settings& s) noexcept
    {
        // gehaltene Noten sortieren (aufsteigend oder in Anschlag-Reihenfolge), Oktaven anhängen
        std::array<Held, 32> sorted {};
        for (int i = 0; i < numHeld; ++i) sorted[static_cast<size_t> (i)] = held[static_cast<size_t> (i)];
        if (s.mode == Played)
            std::sort (sorted.begin(), sorted.begin() + numHeld, [] (const Held& a, const Held& b) { return a.order < b.order; });
        else
            std::sort (sorted.begin(), sorted.begin() + numHeld, [] (const Held& a, const Held& b) { return a.note < b.note; });
        const int octs = std::clamp (s.octaves, 1, 3);
        const int n = numHeld * octs;
        int k = 0;
        switch (s.mode)
        {
            case Down:   k = n - 1 - (index % n); break;
            case UpDown: { const int len = n > 1 ? 2 * n - 2 : 1; const int p = index % len; k = p < n ? p : len - p; break; }
            case Random: k = static_cast<int> (rng.uni() * static_cast<float> (n)) % n; break;
            default:     k = index % n; break;
        }
        const auto& h = sorted[static_cast<size_t> (k % numHeld)];
        lastVel = h.vel;
        return std::clamp (h.note + 12 * (k / numHeld), 0, 127);
    }

    void Arpeggiator::stopCurrent (juce::MidiBuffer& out, int pos) noexcept
    {
        if (current >= 0) out.addEvent (juce::MidiMessage::noteOff (1, current), pos);
        current = -1;
        offIn = -1.0;
    }

    void Arpeggiator::process (const juce::MidiBuffer& in, juce::MidiBuffer& out, int numSamples, const Settings& s) noexcept
    {
        out.clear();
        if (! s.on)
        {
            if (wasOn) { stopCurrent (out, 0); numHeld = 0; wasOn = false; }
            out.addEvents (in, 0, numSamples, 0);
            return;
        }
        if (! wasOn) { numHeld = 0; current = -1; offIn = -1.0; wasOn = true; }

        const double stepLen = std::max (16.0, s.stepBeats * 60.0 / std::max (20.0, s.bpm) * sr);
        const double gateLen = std::clamp (static_cast<double> (s.gate), 0.05, 1.0) * stepLen;

        constexpr double inf = 1.0e18;
        // Zeiten in Samples ab Blockanfang
        double tStep = samplesToStep;
        if (s.hostSync)
        {
            // Schritt-Raster aus der Songposition
            const double beats = s.ppq / s.stepBeats;
            const double fl = std::floor (beats + 1.0e-9);
            const double frac = beats - fl;
            tStep = frac < 1.0e-6 ? 0.0 : (1.0 - frac) * stepLen;
            step = static_cast<int> (fl) + (frac < 1.0e-6 ? 0 : 1);
        }
        double tOff = offIn >= 0.0 ? offIn : inf;

        auto it = in.begin();
        for (;;)
        {
            const double tEv = it != in.end() ? static_cast<double> ((*it).samplePosition) : inf;
            const double tS = numHeld > 0 ? tStep : inf;
            const double t = std::min ({ tEv, tOff, tS });
            if (t >= static_cast<double> (numSamples)) break;
            const int p = std::clamp (static_cast<int> (t), 0, numSamples - 1);

            if (tOff <= tEv && tOff <= tS)
            {
                if (current >= 0) out.addEvent (juce::MidiMessage::noteOff (1, current), p);
                current = -1;
                tOff = inf;
                continue;
            }
            if (tEv <= tS)
            {
                const auto m = (*it).getMessage();
                ++it;
                if (m.isNoteOn())
                {
                    const bool first = numHeld == 0;
                    addHeld (m.getNoteNumber(), m.getFloatVelocity());
                    if (first && ! s.hostSync) { tStep = tEv; step = 0; }        // frei: sofort mit der ersten Taste
                }
                else if (m.isNoteOff())
                {
                    removeHeld (m.getNoteNumber());
                    if (numHeld == 0)
                    {
                        if (current >= 0) out.addEvent (juce::MidiMessage::noteOff (1, current), p);
                        current = -1;
                        tOff = inf;
                    }
                }
                else
                {
                    if (m.isAllNotesOff() || m.isAllSoundOff())
                    {
                        numHeld = 0;
                        if (current >= 0) out.addEvent (juce::MidiMessage::noteOff (1, current), p);
                        current = -1;
                        tOff = inf;
                    }
                    out.addEvent (m, p);
                }
                continue;
            }
            // Schritt
            if (current >= 0) out.addEvent (juce::MidiMessage::noteOff (1, current), p);
            const int len = sequenceLength (s);
            const int note = noteAt (len > 0 ? ((step % len) + len) % len : 0, s);
            out.addEvent (juce::MidiMessage::noteOn (1, note, juce::jlimit (0.01f, 1.f, lastVel)), p);
            current = note;
            tOff = tStep + gateLen;
            ++step;
            tStep += stepLen;
        }
        samplesToStep = numHeld > 0 ? std::max (0.0, tStep - numSamples) : 0.0;
        offIn = tOff < inf ? std::max (0.0, tOff - numSamples) : -1.0;
    }
}
