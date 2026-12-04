// ARP (Arpeggiator) und PUMP (Sidechain-Pumpen)
#include "TestUtil.h"
#include "music/Arpeggiator.h"

namespace test
{
    namespace
    {
        using namespace ayx;
        using namespace ayx::params;
        constexpr double SR4 = 48000.0;

        struct Hit { int pos; int note; bool on; };

        // Arp über mehrere Blöcke laufen lassen; Eingabe-Ereignisse (Zeit in Samples)
        std::vector<Hit> runArp (music::Arpeggiator::Settings s, const std::vector<Hit>& input, int total, int block = 512)
        {
            music::Arpeggiator a;
            a.prepare (SR4);
            std::vector<Hit> out;
            juce::MidiBuffer in, res;
            res.ensureSize (4096);
            for (int start = 0; start < total; start += block)
            {
                in.clear();
                for (const auto& h : input)
                    if (h.pos >= start && h.pos < start + block)
                        in.addEvent (h.on ? juce::MidiMessage::noteOn (1, h.note, 0.8f) : juce::MidiMessage::noteOff (1, h.note), h.pos - start);
                if (s.hostSync) s.ppq = static_cast<double> (start) / SR4 * s.bpm / 60.0 + 0.1;
                a.process (in, res, block, s);
                for (const auto m : res)
                {
                    const auto msg = m.getMessage();
                    if (msg.isNoteOnOrOff()) out.push_back ({ start + m.samplePosition, msg.getNoteNumber(), msg.isNoteOn() });
                }
            }
            return out;
        }

        juce::String ons (const std::vector<Hit>& h, int maxN)
        {
            juce::String s;
            int c = 0;
            for (const auto& x : h) if (x.on && c++ < maxN) s << x.note << " ";
            return s.trim();
        }
    }

    void v4Tests (Ctx& ctx)
    {
        ctx.begin ("ARP und PUMP");
        const std::vector<Hit> chord { { 100, 60, true }, { 100, 64, true }, { 100, 67, true }, { 40000, 60, false }, { 40000, 64, false }, { 40000, 67, false } };
        music::Arpeggiator::Settings s;
        s.on = true; s.bpm = 120.0; s.stepBeats = 0.25; s.gate = 0.5f; s.octaves = 1;   // 1/16 bei 120 BPM = 6000 Samples

        auto up = runArp (s, chord, 50000);
        ctx.check (ons (up, 6) == "60 64 67 60 64 67", "ARP UP: " + ons (up, 6));
        bool timing = up.size() >= 2 && up[0].on && up[0].pos == 100;
        int k = 0;
        for (const auto& h : up) if (h.on) { timing = timing && h.pos == 100 + 6000 * k; ++k; }
        ctx.check (timing, "ARP: erster Schritt sofort mit der Taste, dann genau alle 1/16 (6000 Samples bei 120 BPM)");
        bool gateOk = true;
        for (size_t i = 0; i + 1 < up.size(); ++i)
            if (up[i].on && ! up[i + 1].on && up[i + 1].note == up[i].note && up[i + 1].pos - up[i].pos != 3000) gateOk = false;
        ctx.check (gateOk, "ARP: GATE 50 % = jede Note klingt einen halben Schritt");
        int balance = 0;
        for (const auto& h : up) balance += h.on ? 1 : -1;
        ctx.check (balance == 0 && ! up.empty() && up.back().pos <= 40000 + 1, "ARP: Loslassen beendet sofort, keine haengenden Noten");

        s.mode = music::Arpeggiator::Down;
        ctx.check (ons (runArp (s, chord, 50000), 4) == "67 64 60 67", "ARP DOWN: " + ons (runArp (s, chord, 50000), 4));
        s.mode = music::Arpeggiator::UpDown;
        ctx.check (ons (runArp (s, chord, 50000), 5) == "60 64 67 64 60", "ARP UP/DOWN: " + ons (runArp (s, chord, 50000), 5));
        s.mode = music::Arpeggiator::Up; s.octaves = 2;
        ctx.check (ons (runArp (s, chord, 50000), 6) == "60 64 67 72 76 79", "ARP 2 Oktaven: " + ons (runArp (s, chord, 50000), 6));
        s.octaves = 1; s.mode = music::Arpeggiator::Played;
        const std::vector<Hit> played { { 100, 67, true }, { 100, 60, true }, { 100, 64, true }, { 30000, 60, false }, { 30000, 64, false }, { 30000, 67, false } };
        ctx.check (ons (runArp (s, played, 40000), 3) == "67 60 64", "ARP PLAYED: in Anschlag-Reihenfolge");
        s.mode = music::Arpeggiator::Up; s.hostSync = true;
        auto hs = runArp (s, chord, 50000);
        ctx.check (! hs.empty() && hs[0].on && std::abs ((hs[0].pos % 6000) - 3600) <= 1, "ARP im Host: auf dem Raster der Songposition (erster Schritt bei Sample " + juce::String (hs.empty() ? -1 : hs[0].pos) + ")");
        s.hostSync = false; s.on = false;
        auto thru = runArp (s, chord, 50000);
        ctx.check (thru.size() == 6 && thru[0].pos == 100, "ARP aus: Noten gehen unveraendert durch");

        // im Plugin: gehaltener Akkord ergibt eine Folge einzelner Anschlaege
        {
            auto p = makeProc (SR4, 512);
            p->applyFactoryPreset (PresetLibrary::indexOf ("Dark Pluck"));
            set (*p, ArpOn, 1.f); set (*p, ArpDiv, 3.f); set (*p, Bpm, 120.f); set (*p, ChordType, 0.f);   // 1/8 = 0.25 s
            auto b = render (*p, { on (SR4, 0.0, 60, 0.8f), on (SR4, 0.0, 64, 0.8f), on (SR4, 0.0, 67, 0.8f),
                                   off (SR4, 2.0, 60), off (SR4, 2.0, 64), off (SR4, 2.0, 67) }, SR4, 2.5, 512);
            int onsets = 0;
            float prev = 0.f;
            for (int w = 0; w + 480 < static_cast<int> (2.0 * SR4); w += 480)
            {
                const float e = rms (b, w, 480);
                if (e > prev * 1.8f && e > 1.0e-3f) ++onsets;
                prev = e;
            }
            ctx.check (onsets >= 6 && onsets <= 9, "ARP im Plugin: 2 s mit 1/8 ergibt einzelne Anschlaege (" + juce::String (onsets) + ", erwartet 8)");
        }

        // PUMP: gehaltene Flaeche faellt auf jedem Viertel ab und kommt wieder
        {
            auto pumpDepth = [] (float amount)
            {
                auto p = makeProc (SR4, 512);
                for (const auto& d : defs()) set (*p, d.index, d.def);           // ruhige Sinus-Flaeche
                set (*p, AEngine, 2.f); set (*p, APadMorph, 0.f); set (*p, APadUnison, 0.f); set (*p, AAttack, 5.f);
                set (*p, DriftPitch, 0.f); set (*p, DriftCutoff, 0.f); set (*p, DriftPan, 0.f); set (*p, ChoOn, 0.f); set (*p, RevOn, 0.f);
                set (*p, PumpAmount, amount); set (*p, PumpDiv, 2.f); set (*p, Bpm, 120.f); set (*p, ArpOn, 0.f);
                auto b = render (*p, { on (SR4, 0.0, 60, 0.8f), on (SR4, 0.0, 67, 0.8f) }, SR4, 4.0, 512);
                // Pegel in 10-ms-Fenstern ueber 2 Sekunden (ab 1.5 s, Flaeche steht)
                float lo = 1e9f, hi = 0.f;
                for (int w = static_cast<int> (1.5 * SR4); w < static_cast<int> (3.5 * SR4); w += 480)
                { const float e = rms (b, w, 480); lo = std::min (lo, e); hi = std::max (hi, e); }
                return dB (hi) - dB (lo);
            };
            const float none = pumpDepth (0.f), strong = pumpDepth (80.f);
            ctx.check (none < 3.f && strong > 9.f, "PUMP: Pegel-Schwankung ohne " + juce::String (none, 1) + " dB, mit 80 % " + juce::String (strong, 1) + " dB");
            auto p = makeProc (SR4, 512);
            p->applyFactoryPreset (PresetLibrary::indexOf ("Moonlit Pad"));
            set (*p, PumpAmount, 100.f); set (*p, Bpm, 120.f);
            auto b = render (*p, { on (SR4, 0.0, 60, 0.8f) }, SR4, 2.0, 512);
            float worst = 0.f;
            for (int i = 2; i < b.getNumSamples(); ++i)
                worst = std::max (worst, std::abs (b.getSample (0, i) - 2.f * b.getSample (0, i - 1) + b.getSample (0, i - 2)));
            ctx.check (allFinite (b) && worst < 0.02f, "PUMP 100 %: ohne Knacken (groesster Sprung " + juce::String (worst, 4) + ")");
        }
    }
}
