#include "Idea.h"
#include "Scales.h"
#include "dsp/DspUtil.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace ayx::music
{
    namespace
    {
        struct Onset { int step, length; };
        using Bar = std::vector<Onset>;

        // Gewichte für Anschläge pro Sechzehntel (ein Takt), je Stil
        const float rhythmWeights[3][16] = {
            { 1.0f, .05f, .15f, .55f,  .15f, .05f, .60f, .15f,  .70f, .05f, .50f, .35f,  .50f, .10f, .45f, .15f },   // TRAP
            { 1.0f, .02f, .05f, .15f,  .35f, .02f, .50f, .05f,  .60f, .02f, .15f, .10f,  .45f, .02f, .30f, .05f },   // CLOUD
            { .90f, .05f, .10f, .70f,  .10f, .15f, .65f, .30f,  .20f, .10f, .70f, .40f,  .15f, .55f, .30f, .10f } }; // DRILL

        int notesPerBar (int density, int style, dsp::Rng& rng)
        {
            static const int lo[3] = { 2, 4, 6 }, hi[3] = { 3, 5, 8 };
            const int d = std::clamp (density, 0, 2);
            int n = lo[d] + static_cast<int> (rng.uni() * static_cast<float> (hi[d] - lo[d] + 1));
            n = std::min (n, hi[d]);
            if (style == 1) n = std::max (2, n - 1);          // CLOUD: luftiger
            return n;
        }

        Bar makeBar (int style, int count, dsp::Rng& rng)
        {
            const int st = std::clamp (style, 0, 2);
            std::array<float, 16> w {};
            for (int i = 0; i < 16; ++i) w[static_cast<size_t> (i)] = rhythmWeights[st][i];
            std::vector<int> on;
            if (rng.uni() < (st == 1 ? 1.f : 0.88f)) { on.push_back (0); w[0] = 0.f; }    // meist auf der Eins
            while (static_cast<int> (on.size()) < count)
            {
                float sum = 0.f;
                for (float x : w) sum += x;
                if (sum <= 0.f) break;
                float r = rng.uni() * sum;
                int pick = 15;
                for (int i = 0; i < 16; ++i) { r -= w[static_cast<size_t> (i)]; if (r <= 0.f) { pick = i; break; } }
                on.push_back (pick);
                w[static_cast<size_t> (pick)] = 0.f;
                if (pick > 0) w[static_cast<size_t> (pick - 1)] *= 0.3f;            // keine Trauben direkt nebeneinander
                if (pick < 15) w[static_cast<size_t> (pick + 1)] *= 0.3f;
            }
            std::sort (on.begin(), on.end());
            Bar bar;
            for (size_t i = 0; i < on.size(); ++i)
            {
                const int next = i + 1 < on.size() ? on[i + 1] : 16;
                const int gap = next - on[i];
                int len = gap;
                if (st == 0) len = gap > 2 ? gap - 1 : gap;                        // TRAP: kleine Pause davor
                else if (st == 2) len = std::min (gap, rng.uni() < 0.5f ? 1 : 2);   // DRILL: kurz, abgehackt
                bar.push_back ({ on[i], std::max (1, len) });
            }
            return bar;
        }

        // kleine Abweichung eines Takts: einen Anschlag verschieben, weglassen oder dazunehmen
        Bar vary (const Bar& b, int style, dsp::Rng& rng)
        {
            Bar out = b;
            const float r = rng.uni();
            if (out.size() > 2 && r < 0.35f)
                out.erase (out.begin() + 1 + static_cast<long> (rng.uni() * static_cast<float> (out.size() - 1)) % static_cast<long> (out.size() - 1));
            else if (r < 0.7f && ! out.empty())
            {
                const size_t k = out.size() > 1 ? 1 + static_cast<size_t> (rng.uni() * static_cast<float> (out.size() - 1)) % (out.size() - 1) : 0;
                const int prev = k > 0 ? out[k - 1].step : -1, next = k + 1 < out.size() ? out[k + 1].step : 16;
                const int s = out[k].step + (rng.uni() < 0.5f ? -1 : 1);
                if (s > prev && s < next && s >= 0) out[k].step = s;
            }
            // Längen neu (bis zum nächsten Anschlag)
            for (size_t i = 0; i < out.size(); ++i)
            {
                const int next = i + 1 < out.size() ? out[i + 1].step : 16;
                const int gap = next - out[i].step;
                int len = std::min (out[i].length, gap);
                if (style == 1) len = gap;
                out[i].length = std::max (1, len);
            }
            return out;
        }

        // Schlusstakt: nach der Mitte ein langer Ton bis zum Taktende (Auflösung)
        Bar ending (const Bar& b)
        {
            Bar out;
            for (const auto& o : b) if (o.step < 10) out.push_back (o);
            if (out.empty()) out.push_back ({ 0, 16 });
            out.back().length = 16 - out.back().step;
            return out;
        }

        std::vector<Bar> makeRhythm (const IdeaSettings& s, dsp::Rng& rng)
        {
            const int count = notesPerBar (s.density, s.style, rng);
            const Bar a = makeBar (s.style, count, rng);
            std::vector<Bar> bars;
            if (s.bars <= 2) { bars.push_back (a); bars.push_back (ending (vary (a, s.style, rng))); }
            else { bars.push_back (a); bars.push_back (vary (a, s.style, rng)); bars.push_back (a); bars.push_back (ending (vary (a, s.style, rng))); }
            return bars;
        }

        bool isChordTone (int degree, int scaleSize) { const int d = ((degree % scaleSize) + scaleSize) % scaleSize; return d == 0 || d == 2 || d == 4; }

        // Stufen für den ersten Takt (Motiv)
        std::vector<int> makeMotif (const Bar& bar, int scaleSize, dsp::Rng& rng)
        {
            std::vector<int> deg;
            const int startPick[] = { 0, 0, 0, 2, 2, 4, 4, scaleSize };
            int cur = startPick[static_cast<int> (rng.uni() * 7.99f)];
            for (size_t i = 0; i < bar.size(); ++i)
            {
                if (i > 0)
                {
                    // meist Schritte, selten Sprünge; leichte Neigung nach unten (dunkel)
                    const float r = rng.uni();
                    int step = 0;
                    if (r < 0.28f) step = -1;
                    else if (r < 0.46f) step = 1;
                    else if (r < 0.58f) step = -2;
                    else if (r < 0.68f) step = 2;
                    else if (r < 0.80f) step = 0;
                    else if (r < 0.88f) step = -3;
                    else if (r < 0.95f) step = 3;
                    else step = rng.uni() < 0.5f ? 4 : -4;
                    cur = std::clamp (cur + step, -2, scaleSize + 3);
                }
                // betonte Zählzeiten (1 und 3) bekommen Akkordtöne (Grundton, Terz, Quinte)
                if ((bar[i].step % 8) == 0 && ! isChordTone (cur, scaleSize) && rng.uni() < 0.75f)
                    cur += (rng.uni() < 0.5f ? -1 : 1);
                deg.push_back (cur);
            }
            return deg;
        }

        std::vector<int> makeDegrees (const std::vector<Bar>& bars, int scaleSize, dsp::Rng& rng)
        {
            std::vector<int> motif = makeMotif (bars[0], scaleSize, rng);
            std::vector<int> out;
            for (size_t b = 0; b < bars.size(); ++b)
            {
                const auto& bar = bars[b];
                const bool last = b + 1 == bars.size();
                std::vector<int> d (bar.size());
                for (size_t i = 0; i < bar.size(); ++i) d[i] = motif[std::min (i, motif.size() - 1)];
                if (b == 1 && ! last && d.size() > 1)          // Wiederholung mit kleiner Abweichung
                {
                    const size_t k = 1 + static_cast<size_t> (rng.uni() * static_cast<float> (d.size() - 1)) % (d.size() - 1);
                    d[k] += rng.uni() < 0.5f ? -1 : 1;
                }
                if (last)
                {
                    // Auflösung: zum Grundton hin abwärts
                    d.back() = (d.size() > 1 && d[d.size() - 2] >= scaleSize) ? scaleSize : 0;
                    if (d.size() > 2) d[d.size() - 2] = std::max (d.back() + 1, std::min (d[d.size() - 2], d.back() + 3));
                }
                for (int x : d) out.push_back (x);
            }
            return out;
        }

        IdeaPattern build (const std::vector<Bar>& bars, const std::vector<int>& degrees, const IdeaSettings& s, dsp::Rng& rng)
        {
            IdeaPattern p;
            p.bars = static_cast<int> (bars.size());
            size_t k = 0;
            for (size_t b = 0; b < bars.size(); ++b)
                for (const auto& o : bars[b])
                {
                    if (p.count >= IdeaPattern::maxNotes) break;
                    const int deg = degrees.empty() ? 0 : degrees[k % degrees.size()];
                    ++k;
                    auto& n = p.notes[static_cast<size_t> (p.count++)];
                    n.step = static_cast<int> (b) * 16 + o.step;
                    n.length = o.length;
                    n.note = std::clamp (degreeToNote (deg, s.root, s.scaleType, 60), 36, 96);
                    float v = o.step == 0 ? 0.9f : (o.step == 8 ? 0.82f : 0.64f + 0.12f * rng.uni());
                    v += 0.04f * rng.bi();
                    n.velocity = std::clamp (v, 0.3f, 1.f);
                }
            return p;
        }

        int scaleSizeOf (int type) { return scaleDef (type).size; }
    }

    bool IdeaPattern::operator== (const IdeaPattern& o) const noexcept
    {
        if (bars != o.bars || count != o.count) return false;
        for (int i = 0; i < count; ++i)
        {
            const auto& a = notes[static_cast<size_t> (i)];
            const auto& b = o.notes[static_cast<size_t> (i)];
            if (a.step != b.step || a.length != b.length || a.note != b.note || std::abs (a.velocity - b.velocity) > 0.01f) return false;
        }
        return true;
    }

    IdeaPattern generateIdea (const IdeaSettings& s)
    {
        dsp::Rng rng (s.seed * 2654435761u + 12345u);
        const auto bars = makeRhythm (s, rng);
        const auto deg = makeDegrees (bars, scaleSizeOf (s.scaleType), rng);
        return build (bars, deg, s, rng);
    }

    IdeaPattern rerollNotes (const IdeaPattern& keep, const IdeaSettings& s)
    {
        dsp::Rng rng (s.seed * 2246822519u + 777u);
        std::vector<Bar> bars (static_cast<size_t> (std::max (1, keep.bars)));
        for (int i = 0; i < keep.count; ++i)
        {
            const auto& n = keep.notes[static_cast<size_t> (i)];
            const size_t b = static_cast<size_t> (std::clamp (n.step / 16, 0, keep.bars - 1));
            bars[b].push_back ({ n.step - static_cast<int> (b) * 16, n.length });
        }
        if (bars[0].empty()) bars[0].push_back ({ 0, 4 });
        const auto deg = makeDegrees (bars, scaleSizeOf (s.scaleType), rng);
        auto p = build (bars, deg, s, rng);
        for (int i = 0; i < p.count && i < keep.count; ++i) p.notes[static_cast<size_t> (i)].velocity = keep.notes[static_cast<size_t> (i)].velocity;
        return p;
    }

    IdeaPattern rerollRhythm (const IdeaPattern& keep, const IdeaSettings& s)
    {
        dsp::Rng rng (s.seed * 3266489917u + 99u);
        auto settings = s;
        settings.bars = keep.bars;
        const auto bars = makeRhythm (settings, rng);
        IdeaPattern p;
        p.bars = static_cast<int> (bars.size());
        int k = 0;
        for (size_t b = 0; b < bars.size(); ++b)
            for (const auto& o : bars[b])
            {
                if (p.count >= IdeaPattern::maxNotes) break;
                auto& n = p.notes[static_cast<size_t> (p.count++)];
                n.step = static_cast<int> (b) * 16 + o.step;
                n.length = o.length;
                n.note = keep.count > 0 ? keep.notes[static_cast<size_t> (k % keep.count)].note : 60 + s.root;
                n.velocity = o.step == 0 ? 0.9f : (o.step == 8 ? 0.82f : 0.7f);
                ++k;
            }
        // der letzte Ton bleibt der Schlusston der behaltenen Melodie
        if (p.count > 0 && keep.count > 0) p.notes[static_cast<size_t> (p.count - 1)].note = keep.notes[static_cast<size_t> (keep.count - 1)].note;
        return p;
    }

    //==============================================================================
    juce::MidiFile toMidiFile (const IdeaPattern& p, double bpm)
    {
        constexpr int tpq = 960, tps = tpq / 4;
        juce::MidiMessageSequence seq;
        auto name = juce::MidiMessage::textMetaEvent (3, "AYJAX NIGHT Idea");
        name.setTimeStamp (0);
        seq.addEvent (name);
        auto tempo = juce::MidiMessage::tempoMetaEvent (juce::roundToInt (60000000.0 / std::max (1.0, bpm)));
        tempo.setTimeStamp (0);
        seq.addEvent (tempo);
        auto sig = juce::MidiMessage::timeSignatureMetaEvent (4, 4);
        sig.setTimeStamp (0);
        seq.addEvent (sig);
        for (int i = 0; i < p.count; ++i)
        {
            const auto& n = p.notes[static_cast<size_t> (i)];
            auto on = juce::MidiMessage::noteOn (1, n.note, n.velocity);
            on.setTimeStamp (n.step * tps);
            auto off = juce::MidiMessage::noteOff (1, n.note);
            off.setTimeStamp ((n.step + n.length) * tps);
            seq.addEvent (on);
            seq.addEvent (off);
        }
        seq.updateMatchedPairs();
        auto eot = juce::MidiMessage::endOfTrack();
        eot.setTimeStamp (p.totalSteps() * tps);
        seq.addEvent (eot);
        juce::MidiFile f;
        f.setTicksPerQuarterNote (tpq);
        f.addTrack (seq);
        return f;
    }

    IdeaPattern fromMidiFile (const juce::MidiFile& f, int bars)
    {
        IdeaPattern p;
        p.bars = bars;
        const int tpq = std::max (1, static_cast<int> (f.getTimeFormat()));
        const double tps = tpq / 4.0;
        for (int t = 0; t < f.getNumTracks(); ++t)
        {
            juce::MidiMessageSequence seq (*f.getTrack (t));
            seq.updateMatchedPairs();
            for (int i = 0; i < seq.getNumEvents(); ++i)
            {
                const auto* e = seq.getEventPointer (i);
                if (! e->message.isNoteOn() || p.count >= IdeaPattern::maxNotes) continue;
                const double offT = e->noteOffObject != nullptr ? e->noteOffObject->message.getTimeStamp() : e->message.getTimeStamp() + tps;
                auto& n = p.notes[static_cast<size_t> (p.count++)];
                n.step = juce::roundToInt (e->message.getTimeStamp() / tps);
                n.length = std::max (1, juce::roundToInt ((offT - e->message.getTimeStamp()) / tps));
                n.note = e->message.getNoteNumber();
                n.velocity = e->message.getFloatVelocity();
            }
        }
        return p;
    }

    juce::ValueTree toTree (const IdeaPattern& p)
    {
        juce::ValueTree t ("IDEA");
        t.setProperty ("bars", p.bars, nullptr);
        juce::String s;
        for (int i = 0; i < p.count; ++i)
        {
            const auto& n = p.notes[static_cast<size_t> (i)];
            s << n.step << ":" << n.length << ":" << n.note << ":" << juce::roundToInt (n.velocity * 127.f) << " ";
        }
        t.setProperty ("notes", s.trim(), nullptr);
        return t;
    }

    IdeaPattern fromTree (const juce::ValueTree& t)
    {
        IdeaPattern p;
        p.bars = std::clamp (static_cast<int> (t.getProperty ("bars", 4)), 1, 8);
        juce::StringArray tok;
        tok.addTokens (t.getProperty ("notes").toString(), " ", "");
        for (const auto& s : tok)
        {
            juce::StringArray f;
            f.addTokens (s, ":", "");
            if (f.size() != 4 || p.count >= IdeaPattern::maxNotes) continue;
            auto& n = p.notes[static_cast<size_t> (p.count++)];
            n.step = std::clamp (f[0].getIntValue(), 0, p.bars * 16 - 1);
            n.length = std::clamp (f[1].getIntValue(), 1, 64);
            n.note = std::clamp (f[2].getIntValue(), 0, 127);
            n.velocity = std::clamp (f[3].getIntValue(), 1, 127) / 127.f;
        }
        return p;
    }

    //==============================================================================
    void IdeaSlot::publish (const IdeaPattern& p) noexcept
    {
        seq.fetch_add (1, std::memory_order_acq_rel);
        bars.store (p.bars, std::memory_order_relaxed);
        for (int i = 0; i < p.count; ++i)
        {
            const auto& n = p.notes[static_cast<size_t> (i)];
            step[static_cast<size_t> (i)].store (n.step, std::memory_order_relaxed);
            length[static_cast<size_t> (i)].store (n.length, std::memory_order_relaxed);
            note[static_cast<size_t> (i)].store (n.note, std::memory_order_relaxed);
            vel[static_cast<size_t> (i)].store (n.velocity, std::memory_order_relaxed);
        }
        count.store (p.count, std::memory_order_relaxed);
        seq.fetch_add (1, std::memory_order_release);
    }

    bool IdeaSlot::tryRead (IdeaPattern& out) const noexcept
    {
        const unsigned s0 = seq.load (std::memory_order_acquire);
        if ((s0 & 1u) != 0u) return false;
        IdeaPattern p;
        p.bars = std::clamp (bars.load (std::memory_order_relaxed), 1, 8);
        p.count = std::clamp (count.load (std::memory_order_relaxed), 0, IdeaPattern::maxNotes);
        for (int i = 0; i < p.count; ++i)
        {
            auto& n = p.notes[static_cast<size_t> (i)];
            n.step = step[static_cast<size_t> (i)].load (std::memory_order_relaxed);
            n.length = length[static_cast<size_t> (i)].load (std::memory_order_relaxed);
            n.note = std::clamp (note[static_cast<size_t> (i)].load (std::memory_order_relaxed), 0, 127);
            n.velocity = vel[static_cast<size_t> (i)].load (std::memory_order_relaxed);
        }
        std::atomic_thread_fence (std::memory_order_acquire);
        if (seq.load (std::memory_order_relaxed) != s0) return false;
        out = p;
        return true;
    }

    //==============================================================================
    void IdeaPlayer::stopAll (juce::MidiBuffer& midi, int at) noexcept
    {
        for (int i = 0; i < activeCount; ++i) midi.addEvent (juce::MidiMessage::noteOff (1, active[static_cast<size_t> (i)]), at);
        activeCount = 0;
    }

    void IdeaPlayer::process (juce::MidiBuffer& midi, int n, bool play, double bpm, bool hostPlaying, bool hasPpq, double ppq, const IdeaPattern& p) noexcept
    {
        if (! play || p.count == 0)
        {
            if (wasPlaying) stopAll (midi, 0);
            wasPlaying = false;
            position = -1.f;
            return;
        }
        const double total = p.totalSteps();
        const double sps = std::clamp (bpm, 20.0, 400.0) / 60.0 * 4.0 / sr;      // Sechzehntel pro Probe
        const bool sync = hostPlaying && hasPpq;
        if (! wasPlaying) { pos = 0.0; wasPlaying = true; }
        double a = sync ? ppq * 4.0 : pos;
        a = std::fmod (a, total);
        if (a < 0.0) a += total;
        const double span = n * sps, b = a + span;

        auto offsetOf = [&] (double e) { return std::clamp (static_cast<int> ((e - a) / sps), 0, n - 1); };
        auto inRange = [&] (double e, double& hit) { if (e >= a && e < b) { hit = e; return true; } if (e + total >= a && e + total < b) { hit = e + total; return true; } return false; };

        // erst Note-Offs, dann Note-Ons (gleiche Note nacheinander bleibt sauber)
        for (int i = 0; i < p.count; ++i)
        {
            const auto& nt = p.notes[static_cast<size_t> (i)];
            double hit = 0.0;
            if (inRange (std::min (total, static_cast<double> (nt.step + nt.length)), hit))
            {
                for (int k = 0; k < activeCount; ++k)
                    if (active[static_cast<size_t> (k)] == nt.note)
                    {
                        midi.addEvent (juce::MidiMessage::noteOff (1, nt.note), offsetOf (hit));
                        active[static_cast<size_t> (k)] = active[static_cast<size_t> (--activeCount)];
                        break;
                    }
            }
        }
        for (int i = 0; i < p.count; ++i)
        {
            const auto& nt = p.notes[static_cast<size_t> (i)];
            double hit = 0.0;
            if (inRange (static_cast<double> (nt.step), hit))
            {
                midi.addEvent (juce::MidiMessage::noteOn (1, nt.note, nt.velocity), offsetOf (hit));
                if (activeCount < static_cast<int> (active.size())) active[static_cast<size_t> (activeCount++)] = nt.note;
            }
        }
        pos = a + span;
        position = static_cast<float> (std::fmod (b, total));
    }
}
