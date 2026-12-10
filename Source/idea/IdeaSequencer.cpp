#include "IdeaSequencer.h"

#include <algorithm>
#include <cmath>

namespace ayx::idea
{
    namespace
    {
        // Ein Ereignis auf Tick T klingt ab der ersten Probe, deren Stelle >= T ist (aufrunden, mit kleiner Toleranz
        // gegen Rundungsfehler). Jeder Block nimmt genau die Ticks im Fenster (a - tps, a + (n-1) tps] – aufeinander
        // folgende Blöcke teilen die Zeit lückenlos und ohne Doppel, egal wie groß die Blöcke sind.
        constexpr double eps = 1.0e-6;
        int sampleOf (double tick, double a, double tps, int n) noexcept
        {
            const double s = std::ceil ((tick - a) / tps - eps);
            if (s <= 0.0) return 0;
            return std::min (n - 1, static_cast<int> (s));
        }
    }

    void IdeaSequencer::prepare() noexcept
    {
        for (auto& t : sounding) t.count = 0;
        isRunningA = false;
        running = false;
        hostMode = false;
        followingHost = false;
        expectedHost = -1.0e9;
        pos = 0.0;
    }

    int IdeaSequencer::soundingCount() const noexcept
    {
        int c = 0;
        for (const auto& t : sounding) c += t.count;
        return c;
    }

    void IdeaSequencer::allOff (std::array<juce::MidiBuffer*, numTracks>& out, int sample) noexcept
    {
        for (size_t tr = 0; tr < sounding.size(); ++tr)
        {
            auto& st = sounding[tr];
            for (int i = 0; i < st.count; ++i)
                out[tr]->addEvent (juce::MidiMessage::noteOff (1, st.notes[static_cast<size_t> (i)].pitch), sample);
            st.count = 0;
        }
    }

    void IdeaSequencer::stop (std::array<juce::MidiBuffer*, numTracks>& out, int sample) noexcept
    {
        allOff (out, sample);
        isRunningA = false;
        running = false;
        hostMode = false;
        followingHost = false;
        expectedHost = -1.0e9;
    }

    void IdeaSequencer::noteOn (std::array<juce::MidiBuffer*, numTracks>& out, int track, int pitch, int velocity, double end, int sample) noexcept
    {
        auto& st = sounding[static_cast<size_t> (track)];
        auto& buf = *out[static_cast<size_t> (track)];
        // gleiche Taste klingt noch (Bass-Slide, Wiederholung): erst beenden, dann neu anschlagen
        for (int i = 0; i < st.count; ++i)
            if (st.notes[static_cast<size_t> (i)].pitch == pitch)
            {
                buf.addEvent (juce::MidiMessage::noteOff (1, pitch), sample);
                st.notes[static_cast<size_t> (i)] = st.notes[static_cast<size_t> (st.count - 1)];
                --st.count;
                break;
            }
        if (st.count >= static_cast<int> (st.notes.size()))
        {
            buf.addEvent (juce::MidiMessage::noteOff (1, st.notes[0].pitch), sample);
            st.notes[0] = st.notes[static_cast<size_t> (st.count - 1)];
            --st.count;
        }
        buf.addEvent (juce::MidiMessage::noteOn (1, juce::jlimit (0, 127, pitch), static_cast<juce::uint8> (juce::jlimit (1, 127, velocity))), sample);
        st.notes[static_cast<size_t> (st.count++)] = { pitch, end };
    }

    void IdeaSequencer::offsUpTo (std::array<juce::MidiBuffer*, numTracks>& out, double tick, double a, double tps, int n, bool inclusive) noexcept
    {
        for (size_t tr = 0; tr < sounding.size(); ++tr)
        {
            auto& st = sounding[tr];
            for (int i = 0; i < st.count;)
            {
                const auto& s = st.notes[static_cast<size_t> (i)];
                if (s.end < tick || (inclusive && s.end <= tick))
                {
                    out[tr]->addEvent (juce::MidiMessage::noteOff (1, s.pitch), sampleOf (s.end, a, tps, n));
                    st.notes[static_cast<size_t> (i)] = st.notes[static_cast<size_t> (st.count - 1)];
                    --st.count;
                }
                else
                    ++i;
            }
        }
    }

    void IdeaSequencer::chase (const PlayPattern& pat, double at, double lo, std::array<juce::MidiBuffer*, numTracks>& out) noexcept
    {
        // Töne, die an dieser Stelle schon klingen müssten (Start mitten in einem Akkord): sofort anschlagen.
        // Töne ab "lo" startet der Block selbst.
        for (int i = 0; i < pat.count; ++i)
        {
            const auto& nt = pat.notes[static_cast<size_t> (i)];
            if (static_cast<double> (nt.start) > lo) break;
            const double e = std::min (nt.end, pat.length);
            if (e > at + 1.0) noteOn (out, nt.track, nt.pitch, nt.velocity, e, 0);
        }
    }

    void IdeaSequencer::process (const Transport& t, int n, std::array<juce::MidiBuffer*, numTracks>& out) noexcept
    {
        const bool fresh = patterns.fetch();
        const auto& pat = patterns.front();
        const bool want = wantPlay.load();
        const bool loopOn = loop.load();

        if (! want || pat.length <= 0 || pat.count <= 0 || n <= 0 || t.sampleRate <= 0.0 || t.bpm <= 0.0)
        {
            if (isRunningA) stop (out, 0);
            return;
        }

        const double len = static_cast<double> (pat.length);
        const double tps = t.bpm * ticksPerQuarter / (60.0 * t.sampleRate);    // Ticks je Probe
        bool needChase = false;

        if (isRunningA && fresh) { allOff (out, 0); needChase = true; }

        if (t.hostPlaying)
        {
            const double abs = t.ppq * ticksPerQuarter;
            if (! isRunningA || ! hostMode || std::abs (abs - expectedHost) > 2.0)
            {
                // Start, Wechsel zum Host-Takt oder Sprung (Loop des Hosts, Klick in die Zeitleiste)
                if (isRunningA) allOff (out, 0);
                needChase = true;
                if (! isRunningA || ! hostMode) remaining = len;
                pos = std::fmod (abs, len);
                if (pos < 0.0) pos += len;
            }
            // sonst läuft die eigene Stelle lückenlos weiter (kleine Rundungsunterschiede des Hosts erzeugen keine Doppel)
            hostMode = true;
            expectedHost = abs + static_cast<double> (n) * tps;
        }
        else
        {
            if (isRunningA && hostMode)
            {
                // der Host hat angehalten: die Vorschau hält mit an
                stop (out, 0);
                wantPlay = false;
                return;
            }
            if (! isRunningA) { pos = 0.0; remaining = len; needChase = true; }
            hostMode = false;
            expectedHost = -1.0e9;
        }
        if (pos >= len || pos < 0.0) pos = 0.0;
        if (! isRunningA) { isRunningA = true; running = true; }
        followingHost = hostMode;
        if (loopOn != lastLoop)
        {
            if (! loopOn) remaining = len - pos;        // Loop aus: diesen Durchgang zu Ende spielen
            lastLoop = loopOn;
        }

        const double a = pos;
        const double e = eps * tps;
        const double lo = a - tps + e;
        double hi = a + static_cast<double> (n - 1) * tps + e;
        bool endHere = false;
        double endTick = 0.0;
        if (! loopOn && remaining <= static_cast<double> (n) * tps)
        {
            endHere = true;
            endTick = a + remaining;
            hi = std::min (hi, endTick - e);
        }

        if (needChase) chase (pat, pos, lo, out);

        for (int cycle = lo < 0.0 ? -1 : 0;; ++cycle)
        {
            const double c0 = static_cast<double> (cycle) * len;
            if (c0 > hi) break;
            // erster Ton mit c0 + start > lo
            const double from = lo - c0;
            const auto last = pat.notes.begin() + pat.count;
            const auto first = std::upper_bound (pat.notes.begin(), last, from,
                                                 [] (double v, const PlayNote& x) { return v < static_cast<double> (x.start); });
            for (auto it = first; it != last; ++it)
            {
                const double s = c0 + it->start;
                if (s > hi) break;
                offsUpTo (out, s, a, tps, n, true);                       // erst die Töne beenden, die hier enden
                const double end = c0 + std::min (it->end, pat.length);
                noteOn (out, it->track, it->pitch, it->velocity, end, sampleOf (s, a, tps, n));
            }
        }
        offsUpTo (out, hi, a, tps, n, true);
        const double b = a + static_cast<double> (n) * tps;

        if (endHere)
        {
            stop (out, sampleOf (endTick, a, tps, n));
            wantPlay = false;
            uiTick = 0.0;
            return;
        }
        if (! loopOn) remaining -= b - a;

        // zurück in den Bereich 0..len (die klingenden Töne wandern mit)
        const double wrapped = std::fmod (b, len);
        const double shift = b - wrapped;
        if (shift > 0.0)
            for (auto& st : sounding)
                for (int i = 0; i < st.count; ++i) st.notes[static_cast<size_t> (i)].end -= shift;
        pos = wrapped;
        uiTick = pos;
    }
}
