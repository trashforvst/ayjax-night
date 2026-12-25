// Tests für Schritt 2-6: Layer, Effekte und LFOs, Spielhilfen (Scale Lock, Akkorde, Strum, Humanize),
// MIDI Learn, IDEA, Presets (Bibliothek, eigene Presets, Favoriten, Umschalten ohne Knacken).

#include "TestUtil.h"
#include "music/Scales.h"
#include "ui/PresetBrowser.h"

using namespace ayx;
using namespace ayx::params;

namespace test
{
    namespace
    {
        constexpr double SR = 48000.0;

        void neutral (Proc& p, int engine)
        {
            p.setMacroTable (MacroTable {});
            for (const auto& d : defs()) set (p, d.index, d.def);
            set (p, AEngine, static_cast<float> (engine));
            set (p, TapeOn, 0.f); set (p, RevOn, 0.f); set (p, TapeNoise, 0.f);
            set (p, DriftPitch, 0.f); set (p, DriftCutoff, 0.f); set (p, DriftPan, 0.f);
            set (p, ACutoff, 20000.f); set (p, AFenvAmt, 0.f); set (p, AKeytrack, 0.f);
            set (p, APadMorph, 0.f); set (p, APadUnison, 0.f); set (p, AAirVibrato, 0.f); set (p, AAirBreath, 0.f);
        }

        // Spieltakt-Uhr für die Host-Synchronisation
        struct TestPlayHead final : juce::AudioPlayHead
        {
            double bpm = 120.0, ppq = 0.0;
            bool playing = true;
            juce::Optional<PositionInfo> getPosition() const override
            {
                PositionInfo pi;
                pi.setBpm (bpm);
                pi.setIsPlaying (playing);
                pi.setPpqPosition (ppq);
                return pi;
            }
        };

        // Hüllkurve: Effektivwert in Fenstern
        std::vector<float> envelope (const juce::AudioBuffer<float>& b, int win)
        {
            std::vector<float> e;
            for (int s = 0; s + win <= b.getNumSamples(); s += win) e.push_back (rms (b, s, win));
            return e;
        }

        int firstAbove (const juce::AudioBuffer<float>& b, int from, int to, float thr)
        {
            for (int i = std::max (0, from); i < std::min (to, b.getNumSamples()); ++i)
                for (int c = 0; c < b.getNumChannels(); ++c)
                    if (std::abs (b.getSample (c, i)) > thr) return i;
            return -1;
        }

        float maxJump (const juce::AudioBuffer<float>& b)
        {
            float m = 0.f;
            for (int c = 0; c < b.getNumChannels(); ++c)
                for (int i = 1; i < b.getNumSamples(); ++i) m = std::max (m, std::abs (b.getSample (c, i) - b.getSample (c, i - 1)));
            return m;
        }

        void callTimer (Proc& p) { p.runPresetTimerForTests(); }
        float midiHz (float n) { return 440.f * std::pow (2.f, (n - 69.f) / 12.f); }
    }

    //==============================================================================
    void layerTests (Ctx& ctx)
    {
        ctx.begin ("Layer A / B und die neuen Engines (PAD, AIR)");

        // jede Engine auf jedem Layer klingt, ausgeschaltete Layer schweigen
        for (int L = 0; L < 2; ++L)
            for (int e = 0; e < engineNames().size(); ++e)
            {
                auto p = makeProc (SR, 512);
                neutral (*p, 0);
                set (*p, lp (0, AOn), L == 0 ? 1.f : 0.f);
                set (*p, lp (1, AOn), L == 1 ? 1.f : 0.f);
                set (*p, lp (L, AEngine), static_cast<float> (e));
                set (*p, lp (L, ALevel), 0.f);
                set (*p, lp (L, AAttack), 5.f); set (*p, lp (L, ASustain), 100.f);
                auto b = render (*p, { on (SR, 0.0, 60, 0.9f), off (SR, 1.0, 60) }, SR, 1.0, 512);
                ctx.check (allFinite (b) && rms (b) > 1.0e-3f, juce::String ("Layer ") + (L == 0 ? "A" : "B") + " " + engineNames()[e] + " klingt ("
                           + juce::String (dB (rms (b)), 1) + " dB RMS)");
            }
        {
            auto p = makeProc (SR, 512);
            neutral (*p, 0);
            set (*p, AOn, 0.f); set (*p, lp (1, AOn), 0.f);
            auto b = render (*p, { on (SR, 0.0, 60, 0.9f) }, SR, 0.5, 512);
            ctx.check (peak (b) < 1.0e-6f, "beide Layer aus: Stille");
        }
        // beide Layer zusammen ist lauter als einer, und die Stimmenzahl bleibt pro Note eine Stimme
        {
            float level[2] {};
            for (int both = 0; both < 2; ++both)
            {
                auto p = makeProc (SR, 512);
                neutral (*p, 2);
                set (*p, AAttack, 5.f); set (*p, Out, -18.f);
                set (*p, lp (1, AOn), both ? 1.f : 0.f); set (*p, lp (1, AEngine), 2.f); set (*p, lp (1, ALevel), 0.f);
                set (*p, lp (1, AAttack), 5.f); set (*p, lp (1, ACutoff), 20000.f); set (*p, lp (1, AFenvAmt), 0.f);
                set (*p, lp (1, APadMorph), 0.f); set (*p, lp (1, APadUnison), 0.f); set (*p, lp (1, ADetune), 25.f);
                auto b = render (*p, { on (SR, 0.0, 57, 0.8f), on (SR, 0.0, 64, 0.8f), on (SR, 0.0, 69, 0.8f) }, SR, 1.0, 512);
                level[both] = rms (b, static_cast<int> (0.3 * SR), static_cast<int> (0.6 * SR));
                if (both) ctx.check (p->synth.activeVoices() == 3, "3 Noten mit 2 Layern = 3 Stimmen (" + juce::String (p->synth.activeVoices()) + ")");
            }
            ctx.check (dB (level[1]) - dB (level[0]) > 1.5f, "Layer B kommt dazu (+" + juce::String (dB (level[1]) - dB (level[0]), 1) + " dB)");
        }
        // PAD-Unison: mehr Stimmen = breiter (L/R unterschiedlich), mit 0 % mono-gleich
        for (float uni : { 0.f, 100.f })
        {
            auto p = makeProc (SR, 512);
            neutral (*p, 2);
            set (*p, APadUnison, uni); set (*p, APadMorph, 50.f); set (*p, AAttack, 5.f);
            auto b = render (*p, { on (SR, 0.0, 57, 0.8f) }, SR, 1.0, 512);
            double side = 0.0, mid = 0.0;
            for (int i = static_cast<int> (0.3 * SR); i < b.getNumSamples(); ++i)
            {
                const double l = b.getSample (0, i), r = b.getSample (1, i);
                side += (l - r) * (l - r); mid += (l + r) * (l + r);
            }
            const float ratio = static_cast<float> (10.0 * std::log10 ((side + 1e-20) / (mid + 1e-20)));
            if (uni < 1.f) ctx.check (ratio < -60.f, "PAD Unison 0 %: mono (Seite/Mitte " + juce::String (ratio, 1) + " dB)");
            else ctx.check (ratio > -20.f && ratio < 0.f, "PAD Unison 100 %: breit, aber monotauglich (Seite/Mitte " + juce::String (ratio, 1) + " dB)");
        }
        // AIR: Vokal verschiebt die Klangfarbe (Schwerpunkt sinkt von A nach U)
        {
            float centroid[2] {};
            for (int k = 0; k < 2; ++k)
            {
                auto p = makeProc (SR, 512);
                neutral (*p, 3);
                set (*p, AAirVowel, k == 0 ? 0.f : 100.f); set (*p, AAttack, 5.f);
                auto b = render (*p, { on (SR, 0.0, 48, 0.8f) }, SR, 1.0, 512);
                int n = 0;
                const auto ps = powerSpectrum (b, -1, static_cast<int> (0.3 * SR), 16384, n);
                double num = 0.0, den = 0.0;
                for (size_t i = 1; i < ps.size(); ++i) { num += static_cast<double> (i) * ps[i]; den += ps[i]; }
                centroid[k] = static_cast<float> (num / std::max (den, 1e-20) * SR / n);
            }
            ctx.check (centroid[1] < centroid[0] * 0.8f, "AIR: Vokal A -> U wird dunkler (Schwerpunkt " + juce::String (centroid[0], 0) + " -> " + juce::String (centroid[1], 0) + " Hz)");
        }
    }

    //==============================================================================
    void fxTests (Ctx& ctx)
    {
        ctx.begin ("Effekte und LFOs");

        // Delay synchron: 1/4 bei 120 BPM = 500 ms, 1/8. = 375 ms; frei: 260 ms
        struct DCase { bool sync; int div; float ms; double expect; };
        for (const auto& dc : { DCase { true, 2, 0.f, 0.5 }, DCase { true, 6, 0.f, 0.375 }, DCase { false, 0, 260.f, 0.26 } })
        {
            auto p = makeProc (SR, 256);
            neutral (*p, 1);
            set (*p, Bpm, 120.f);
            set (*p, APluckDecay, 0.15f); set (*p, ARelease, 20.f);
            set (*p, DlyMix, 100.f); set (*p, DlyFeedback, 0.f); set (*p, DlyTone, 0.f);
            set (*p, DlySync, dc.sync ? 1.f : 0.f); set (*p, DlyDiv, static_cast<float> (dc.div)); set (*p, DlyTime, dc.ms);
            auto b = render (*p, { on (SR, 0.1, 72, 1.f), off (SR, 0.15, 72) }, SR, 1.4, 256);
            const float pk = peak (b);
            const int t0 = firstAbove (b, 0, b.getNumSamples(), 0.3f * pk);
            const int gap = static_cast<int> (0.15 * SR);
            const float pk2 = peak (b, t0 + gap, b.getNumSamples() - t0 - gap);
            const int t1 = firstAbove (b, t0 + gap, b.getNumSamples(), 0.3f * pk2);
            const double dt = (t1 - t0) / SR;
            ctx.check (t1 > 0 && std::abs (dt - dc.expect) < 0.004, "Delay " + juce::String (dc.sync ? divNames()[dc.div] + " bei 120 BPM" : juce::String (dc.ms, 0) + " ms")
                       + ": Echo nach " + juce::String (dt * 1000.0, 1) + " ms (erwartet " + juce::String (dc.expect * 1000.0, 0) + ")");
        }
        // Delay folgt dem Song-Tempo des Hosts
        {
            auto p = makeProc (SR, 256);
            TestPlayHead ph; ph.bpm = 90.0;
            p->setPlayHead (&ph);
            neutral (*p, 1);
            set (*p, APluckDecay, 0.15f); set (*p, ARelease, 20.f);
            set (*p, DlyMix, 100.f); set (*p, DlyFeedback, 0.f); set (*p, DlySync, 1.f); set (*p, DlyDiv, 3.f);   // 1/8 bei 90 = 333 ms
            auto b = render (*p, { on (SR, 0.1, 72, 1.f), off (SR, 0.15, 72) }, SR, 1.2, 256);
            const int t0 = firstAbove (b, 0, b.getNumSamples(), 0.3f * peak (b));
            const int gap = static_cast<int> (0.15 * SR);
            const int t1 = firstAbove (b, t0 + gap, b.getNumSamples(), 0.3f * peak (b, t0 + gap, b.getNumSamples() - t0 - gap));
            const double dt = (t1 - t0) / SR;
            ctx.check (std::abs (dt - 1.0 / 3.0) < 0.004, "Delay 1/8 bei Host-Tempo 90: " + juce::String (dt * 1000.0, 1) + " ms (erwartet 333)");
            p->setPlayHead (nullptr);
        }

        // LFO 2 (Lautstärke) synchron: Rechteck 1/8 bei 120 BPM -> Periode 250 ms
        {
            auto p = makeProc (SR, 512);
            neutral (*p, 2);
            set (*p, Bpm, 120.f); set (*p, AAttack, 5.f);
            set (*p, L2Shape, 3.f); set (*p, L2Sync, 1.f); set (*p, L2Div, 3.f); set (*p, L2Depth, 100.f);
            auto b = render (*p, { on (SR, 0.0, 57, 0.8f) }, SR, 3.0, 512);
            const auto e = envelope (b, 240);            // 5-ms-Fenster
            const size_t skip = 40;
            double best = -1.0; size_t bestLag = 0;
            for (size_t lag = 20; lag < 100; ++lag)
            {
                double s = 0.0;
                for (size_t i = skip; i + lag < e.size(); ++i) s += static_cast<double> (e[i]) * e[i + lag];
                if (s > best) { best = s; bestLag = lag; }
            }
            float lo = 1e9f, hi = 0.f;
            for (size_t i = skip; i < e.size(); ++i) { lo = std::min (lo, e[i]); hi = std::max (hi, e[i]); }
            ctx.check (bestLag >= 49 && bestLag <= 51, "LFO 2 Rechteck 1/8 bei 120 BPM: Periode " + juce::String (bestLag * 5) + " ms (erwartet 250)");
            ctx.check (dB (hi) - dB (lo) > 20.f, "LFO 2 Tiefe 100 %: Lautstaerke schwankt um " + juce::String (dB (hi) - dB (lo), 1) + " dB");
        }
        // LFO 1 (Filter) frei: bewegt die Helligkeit
        {
            auto p = makeProc (SR, 512);
            neutral (*p, 2);
            set (*p, APadMorph, 50.f); set (*p, ACutoff, 500.f); set (*p, AAttack, 5.f);
            set (*p, L1Shape, 0.f); set (*p, L1Sync, 0.f); set (*p, L1Rate, 2.f); set (*p, L1Depth, 100.f);
            auto b = render (*p, { on (SR, 0.0, 69, 0.8f) }, SR, 2.0, 512);
            const auto e = envelope (b, 480);
            float lo = 1e9f, hi = 0.f;
            for (size_t i = 20; i < e.size(); ++i) { lo = std::min (lo, e[i]); hi = std::max (hi, e[i]); }
            ctx.check (dB (hi) - dB (lo) > 6.f, "LFO 1 auf den Filter: Pegel schwankt um " + juce::String (dB (hi) - dB (lo), 1) + " dB");
        }

        // Jeder Effekt verändert den Klang, wenn er an ist, und nichts, wenn er aus ist (Bypass)
        struct FxCase { const char* name; int onParam; std::vector<std::pair<int, float>> set; };
        const std::vector<FxCase> fx = {
            { "TAPE", TapeOn, { { TapeDrive, 80.f }, { TapeTone, 60.f } } },
            { "WOBBLE", WobOn, { { WobDepth, 80.f } } },
            { "CHORUS", ChoOn, { { ChoMix, 80.f } } },
            { "DELAY", DlyOn, { { DlyMix, 60.f } } },
            { "HALL", RevOn, { { RevMix, 60.f } } },
            { "SHIMMER", RevOn, { { RevMix, 50.f }, { ShimMix, 100.f } } },
            { "REVERSE", RevOn, { { RevMix, 50.f }, { RvsMix, 100.f } } } };
        juce::AudioBuffer<float> dry;
        {
            auto p = makeProc (SR, 512);
            neutral (*p, 0);
            set (*p, WobOn, 0.f); set (*p, ChoOn, 0.f); set (*p, DlyOn, 0.f);
            dry = render (*p, { on (SR, 0.0, 64, 0.8f), off (SR, 0.6, 64) }, SR, 2.0, 512);
        }
        for (const auto& f : fx)
            for (int onOff = 0; onOff < 2; ++onOff)
            {
                auto p = makeProc (SR, 512);
                neutral (*p, 0);
                set (*p, WobOn, 0.f); set (*p, ChoOn, 0.f); set (*p, DlyOn, 0.f);
                for (const auto& kv : f.set) set (*p, kv.first, kv.second);
                set (*p, f.onParam, static_cast<float> (onOff));
                auto b = render (*p, { on (SR, 0.0, 64, 0.8f), off (SR, 0.6, 64) }, SR, 2.0, 512);
                float diff = 0.f;
                for (int c = 0; c < 2; ++c)
                    for (int i = 0; i < b.getNumSamples(); ++i) diff = std::max (diff, std::abs (b.getSample (c, i) - dry.getSample (c, i)));
                if (onOff == 0) ctx.check (diff < 1.0e-6f, juce::String (f.name) + " aus: Klang unveraendert (Abweichung " + juce::String (diff, 8) + ")");
                else ctx.check (diff > 1.0e-3f && allFinite (b), juce::String (f.name) + " an: wirkt (Abweichung " + juce::String (dB (diff), 1) + " dB)");
            }

        // Alles am Anschlag (Rückkopplung, Shimmer, Reverse, Wobble, Crush): stabil, begrenzt, klingt aus
        {
            auto p = makeProc (SR, 512);
            usePreset (*p, "Slow Dusk");
            for (int i : { TapeDrive, TapeCrush, TapeNoise, WobDepth, WobRate, ChoMix, ChoDepth, DlyMix, RevMix, RevSize, ShimMix, RvsMix, Width, L1Depth, L2Depth,
                           Mood, Space, Grit, Motion })
                set (*p, i, def (i).max);
            set (*p, DlyFeedback, 95.f); set (*p, RevDecay, 20.f); set (*p, ChoRate, 5.f); set (*p, L1Rate, 20.f);
            std::vector<Ev> ev;
            juce::Random r (11);
            for (int k = 0; k < 40; ++k)
            {
                const int n = 36 + r.nextInt (60);
                ev.push_back (on (SR, k * 0.2, n, 1.f)); ev.push_back (off (SR, k * 0.2 + 0.5, n));
            }
            auto b = render (*p, ev, SR, 60.0, 512);
            const float pk = peak (b);
            const float mid = rms (b, static_cast<int> (5 * SR), static_cast<int> (3 * SR)), end = rms (b, b.getNumSamples() - static_cast<int> (2 * SR));
            ctx.check (allFinite (b) && pk <= 1.0f, "alle Effekte am Anschlag: endlich und begrenzt (Spitze " + juce::String (dB (pk), 2) + " dBFS)");
            ctx.check (dB (end) < dB (mid) - 30.f, "alle Effekte am Anschlag: klingt aus (" + juce::String (dB (mid), 1) + " -> " + juce::String (dB (end), 1) + " dB)");
        }

        // Effekte während des Spielens umschalten: keine Sprünge
        {
            auto p = makeProc (SR, 128);
            usePreset (*p, "Moonlit Pad");
            set (*p, Out, -6.f);
            int blockNo = 0;
            const int toggles[] = { TapeOn, WobOn, ChoOn, DlyOn, RevOn };
            auto b = render (*p, { on (SR, 0.0, 53, 0.8f), on (SR, 0.0, 60, 0.8f), on (SR, 0.0, 65, 0.8f) }, SR, 6.0, 128, [&] (int)
            {
                ++blockNo;
                if (blockNo > 200 && blockNo % 60 == 0)
                {
                    const int pi = toggles[(blockNo / 60) % 5];
                    set (*p, pi, p->getParamReal (pi) > 0.5f ? 0.f : 1.f);
                }
            });
            const float jump = maxJump (b), ref = maxJump (render (*makeProc (SR, 128), {}, SR, 0.1, 128));
            juce::ignoreUnused (ref);
            float typical = 0.f;
            {
                auto q = makeProc (SR, 128);
                usePreset (*q, "Moonlit Pad");
                set (*q, Out, -6.f);
                typical = maxJump (render (*q, { on (SR, 0.0, 53, 0.8f), on (SR, 0.0, 60, 0.8f), on (SR, 0.0, 65, 0.8f) }, SR, 6.0, 128));
            }
            ctx.check (allFinite (b) && jump < typical * 2.5f + 0.01f, "Effekte im Spiel umschalten: groesster Sprung " + juce::String (jump, 4) + " (ohne Umschalten " + juce::String (typical, 4) + ")");
        }
    }

    //==============================================================================
    void playTests (Ctx& ctx)
    {
        ctx.begin ("Spielhilfen: Scale Lock, Akkorde, Strum, Humanize, MIDI Learn");

        auto pitchOf = [] (Proc& p, int note)
        {
            auto b = render (p, { on (SR, 0.0, note, 0.8f) }, SR, 1.6, 512);
            return peakFrequency (b, -1, static_cast<int> (0.2 * SR), 65536, SR, 40.f, 4000.f);
        };
        // Scale Lock: C# in c-Moll wird C oder D, F# in F-Dur bleibt nicht F#
        {
            auto p = makeProc (SR, 512);
            neutral (*p, 2);
            set (*p, ScaleOn, 1.f); set (*p, ScaleRoot, 0.f); set (*p, ScaleType, 0.f);
            const float f = pitchOf (*p, 61);
            const bool ok = std::abs (cents (f, midiHz (60.f))) < 5.f || std::abs (cents (f, midiHz (62.f))) < 5.f;
            ctx.check (ok, "Scale Lock c-Moll: C# klingt als " + juce::String (f, 1) + " Hz (C = 261.6 / D = 293.7)");
            auto q = makeProc (SR, 512);
            neutral (*q, 2);
            set (*q, ScaleOn, 0.f);
            const float g = pitchOf (*q, 61);
            ctx.check (std::abs (cents (g, midiHz (61.f))) < 5.f, "Scale Lock aus: C# bleibt C# (" + juce::String (g, 1) + " Hz)");
        }
        // alle Skalen: jede Note landet in der Skala
        {
            bool allIn = true;
            juce::String first;
            for (int type = 0; type < scaleNames().size(); ++type)
                for (int root = 0; root < 12; ++root)
                    for (int n = 0; n < 128; ++n)
                    {
                        const int s = music::snap (n, root, type);
                        if (s < 0 || s > 127 || ! music::inScale (s, root, type) || std::abs (s - n) > 2)
                        {
                            if (allIn) first = scaleNames()[type] + " " + noteNames()[root] + ": " + juce::String (n) + " -> " + juce::String (s);
                            allIn = false;
                        }
                    }
            ctx.check (allIn, "Scale Lock: jede Note jeder Skala landet hoechstens 2 Halbtoene entfernt in der Skala " + first);
        }
        // Akkorde: Anzahl Stimmen
        struct CCase { int chord; int voices; };
        for (const auto& cc : { CCase { 1, 3 }, CCase { 2, 4 }, CCase { 3, 5 }, CCase { 7, 3 }, CCase { 11, 3 }, CCase { 12, 4 } })
        {
            auto p = makeProc (SR, 512);
            neutral (*p, 2);
            set (*p, ChordType, static_cast<float> (cc.chord));
            if (cc.chord >= 11) { set (*p, ScaleOn, 1.f); set (*p, ScaleRoot, 5.f); }
            render (*p, { on (SR, 0.0, 65, 0.8f) }, SR, 0.3, 512);
            ctx.check (p->synth.activeVoices() == cc.voices, "Akkord " + chordNames()[cc.chord] + ": " + juce::String (p->synth.activeVoices()) + " Stimmen (erwartet " + juce::String (cc.voices) + ")");
            render (*p, { off (SR, 0.0, 65) }, SR, 8.0, 512);
            ctx.check (p->synth.activeVoices() == 0, "Akkord " + chordNames()[cc.chord] + ": nach dem Loslassen keine Haenger");
        }
        // gleicher Ton aus zwei Akkorden: Note-Off eines Akkords beendet den anderen nicht
        {
            auto p = makeProc (SR, 512);
            neutral (*p, 2);
            set (*p, ChordType, 8.f);                  // OCTAVE: 60 -> 60+72, 72 -> 72+84
            render (*p, { on (SR, 0.0, 60, 0.8f), on (SR, 0.01, 72, 0.8f), off (SR, 0.2, 60) }, SR, 2.5, 512);
            ctx.check (p->synth.activeVoices() >= 2, "Akkorde teilen sich Toene: der gehaltene Akkord klingt weiter (" + juce::String (p->synth.activeVoices()) + " Stimmen)");
            render (*p, { off (SR, 0.0, 72) }, SR, 8.0, 512);
            ctx.check (p->synth.activeVoices() == 0, "danach keine Haenger");
        }
        // Strum: Akkordtöne nacheinander
        {
            auto p = makeProc (SR, 64);
            neutral (*p, 2);
            set (*p, ChordType, 2.f); set (*p, Strum, 120.f);
            std::vector<int> counts;
            render (*p, { on (SR, 0.0, 60, 0.8f) }, SR, 0.5, 64, [&] (int) { counts.push_back (p->synth.activeVoices()); });
            const auto at = [&] (double sec) { return counts[std::min (counts.size() - 1, static_cast<size_t> (sec * SR / 64.0))]; };
            ctx.check (at (0.02) == 1 && at (0.15) == 2 && at (0.45) == 4, "Strum 120 ms: 1 / 2 / 4 Stimmen nach 20 / 150 / 450 ms (" + juce::String (at (0.02)) + " / "
                       + juce::String (at (0.15)) + " / " + juce::String (at (0.45)) + ")");
        }
        // Humanize: Zeit und Anschlag streuen, Ton bleibt in Stimmung (Abweichung klein)
        {
            auto p = makeProc (SR, 512);
            neutral (*p, 2);
            set (*p, Humanize, 100.f);
            double worst = 0.0;
            for (int k = 0; k < 6; ++k)
            {
                const float f = pitchOf (*p, 69);
                worst = std::max (worst, static_cast<double> (std::abs (cents (f, 440.f))));
                render (*p, { off (SR, 0.0, 69) }, SR, 3.0, 512);
            }
            ctx.check (worst < 15.0, "Humanize 100 %: Stimmung bleibt nah (groesste Abweichung " + juce::String (worst, 1) + " ct)");
            // Startzeit streut
            std::vector<int> starts;
            for (int k = 0; k < 8; ++k)
            {
                auto q = makeProc (SR, 32);
                neutral (*q, 1);
                set (*q, Humanize, 100.f);
                // jede Instanz andere Zufallsfolge: vorher unterschiedlich viele Noten spielen
                for (int j = 0; j < k; ++j) render (*q, { on (SR, 0.0, 40, 0.5f), off (SR, 0.01, 40) }, SR, 0.05, 32);
                render (*q, {}, SR, 3.0, 32);
                auto b = render (*q, { on (SR, 0.0, 72, 0.9f) }, SR, 0.2, 32);
                starts.push_back (firstAbove (b, 0, b.getNumSamples(), 1.0e-3f));
            }
            const int spread = *std::max_element (starts.begin(), starts.end()) - *std::min_element (starts.begin(), starts.end());
            ctx.check (spread > 48 && spread < static_cast<int> (0.04 * SR), "Humanize: Einsaetze streuen um " + juce::String (spread / SR * 1000.0, 1) + " ms");
        }

        // MIDI Learn: Regler lernen, steuern, im Zustand speichern, vergessen
        {
            auto p = makeProc (SR, 512);
            neutral (*p, 0);
            p->startMidiLearn (Space);
            render (*p, { cc (SR, 0.0, 21, 127) }, SR, 0.05, 512);
            ctx.check (p->ccForParam (Space) == 21 && p->getLearnTarget() < 0, "MIDI Learn: CC 21 -> SPACE gelernt");
            ctx.check (std::abs (p->getParamReal (Space) - 100.f) < 0.5f, "MIDI Learn: CC 21 = 127 setzt SPACE auf " + juce::String (p->getParamReal (Space), 1));
            render (*p, { cc (SR, 0.0, 21, 0) }, SR, 0.05, 512);
            ctx.check (p->getParamReal (Space) < 0.5f, "MIDI Learn: CC 21 = 0 setzt SPACE auf " + juce::String (p->getParamReal (Space), 1));
            p->startMidiLearn (ACutoff);
            render (*p, { cc (SR, 0.0, 21, 64) }, SR, 0.05, 512);
            ctx.check (p->ccForParam (ACutoff) == 21 && p->ccForParam (Space) < 0, "MIDI Learn: ein CC steuert nur einen Regler (umgelernt)");
            p->startMidiLearn (Grit);
            render (*p, { cc (SR, 0.0, 64, 127), cc (SR, 0.01, 22, 90) }, SR, 0.05, 512);
            ctx.check (p->ccForParam (Grit) == 22, "MIDI Learn: Haltepedal (CC 64) wird nie gelernt");

            const auto state = p->saveState();
            auto q = makeProc (SR, 512);
            q->loadState (state);
            ctx.check (q->ccForParam (ACutoff) == 21 && q->ccForParam (Grit) == 22, "MIDI Learn: Zuordnungen werden im Projekt gespeichert");
            q->forgetMidi (Grit);
            ctx.check (q->ccForParam (Grit) < 0, "MIDI Learn: vergessen");
            p->startMidiLearn (Mood);
            p->cancelMidiLearn();
            render (*p, { cc (SR, 0.0, 30, 10) }, SR, 0.05, 512);
            ctx.check (p->ccForParam (Mood) < 0, "MIDI Learn: abbrechen");
        }
        // Modulationsrad -> MOOD
        {
            auto p = makeProc (SR, 512);
            usePreset (*p, "Moonlit Pad");
            set (*p, Mood, 0.f);
            render (*p, { cc (SR, 0.0, 1, 0) }, SR, 0.2, 512);
            const float before = p->effectiveNorm (ACutoff);
            render (*p, { cc (SR, 0.0, 1, 127) }, SR, 0.2, 512);
            const float after = p->effectiveNorm (ACutoff);
            ctx.check (after > before + 0.05f, "Modulationsrad oeffnet MOOD (Filter " + juce::String (before, 3) + " -> " + juce::String (after, 3) + ")");
        }
    }

    //==============================================================================
    void presetTests (Ctx& ctx)
    {
        ctx.begin ("Presets: Bibliothek, eigene Presets, Favoriten, Umschalten");
        const auto& list = PresetLibrary::factory();
        ctx.check (list.size() >= 8, "mindestens 8 Werkspresets (" + juce::String (list.size()) + ")");
        juce::String counts;
        bool each = true;
        for (const auto& c : PresetLibrary::categories())
        {
            int n = 0;
            for (const auto& p : list) n += p.category == c;
            counts << c << " " << n << "  ";
            each = each && n >= 1 && n <= 20;
        }
        ctx.check (each, "1-20 Presets je Kategorie: " + counts);
        {
            // jede Preset-Datei muss auch geladen werden (ein Wert außerhalb des Bereichs würde das Preset still verwerfen)
            const auto files = juce::File (AYJAX_SOURCE_DIR).getChildFile ("Source/presets/factory").findChildFiles (juce::File::findFiles, false, "*.json");
            ctx.check (files.size() == list.size(), "alle Preset-Dateien geladen: " + juce::String (list.size()) + " von " + juce::String (files.size()));
        }

        // jedes Preset nutzt eine gültige Engine-Kombination und klingt mit allen Makros auf 0 und 100
        {
            int quiet = 0, loud = 0;
            juce::String which;
            for (int i = 0; i < list.size(); ++i)
                for (float m : { 0.f, 100.f })
                {
                    auto p = makeProc (SR, 512);
                    p->applyFactoryPreset (i);
                    for (int k = Mood; k <= Motion; ++k) set (*p, k, m);
                    auto b = render (*p, { on (SR, 0.0, 60, 0.8f), on (SR, 0.0, 67, 0.8f), off (SR, 2.0, 60), off (SR, 2.0, 67) }, SR, 2.5, 512);   // 2 s: auch langsame Pads sind dann da
                    const float pk = peak (b);
                    if (pk < 0.003f) { ++quiet; which << list.getReference (i).name << " "; }
                    if (! allFinite (b) || pk > 1.f) { ++loud; which << list.getReference (i).name << "! "; }
                }
            ctx.check (quiet == 0 && loud == 0, "alle Presets klingen bei Makros 0 % und 100 % (" + which + ")");
        }

        // eigene Presets im Testordner
        const auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("ayjax_night_presets_test");
        dir.deleteRecursively();
        PresetLibrary::setUserRootForTests (dir);
        {
            auto p = makeProc (SR, 512);
            usePreset (*p, "Moonlit Pad");
            set (*p, Mood, 12.f); set (*p, ACutoff, 1234.f); set (*p, lp (1, AOn), 1.f); set (*p, lp (1, AEngine), 3.f);
            auto table = p->getMacroTable();
            table.set (MacroSpace, ShimMix, 0.4f, 1.5f);
            p->setMacroTable (table);
            const auto pre = p->capturePreset ("My Night / Test", "Pads");
            juce::File written;
            const auto err = PresetLibrary::save (pre, false, &written);
            ctx.check (err.isEmpty() && written.existsAsFile() && written.getParentDirectory().getFileName() == "Pads", "eigenes Preset gespeichert: " + written.getFileName() + " " + err);
            ctx.check (PresetLibrary::save (pre, false).isNotEmpty(), "gleicher Name: nicht ohne Nachfrage ueberschrieben");

            PresetRef ref;
            bool found = false;
            for (const auto& r : PresetLibrary::all()) if (! r.factory && r.file == written) { ref = r; found = true; }
            ctx.check (found, "eigenes Preset erscheint in der Liste");
            Preset loaded;
            ctx.check (found && PresetLibrary::load (ref, loaded), "eigenes Preset geladen");
            auto q = makeProc (SR, 512);
            q->applyPreset (loaded, ref.key());
            bool same = true;
            for (int i = 0; i < ScaleOn; ++i) same = same && std::abs (q->getParamReal (i) - p->getParamReal (i)) < 1.0e-3f * std::max (1.f, def (i).max);
            ctx.check (same && q->getMacroTable() == p->getMacroTable(), "eigenes Preset: alle Klang-Regler und die Makro-Tabelle gleich");

            const auto rerr = PresetLibrary::rename (ref, "Renamed One");
            bool renamed = false;
            PresetRef ref2;
            for (const auto& r : PresetLibrary::all()) if (! r.factory && r.name == "Renamed One") { renamed = true; ref2 = r; }
            ctx.check (rerr.isEmpty() && renamed && ! written.existsAsFile(), "umbenennen " + rerr);

            PresetLibrary::setFavorite (ref2.key(), true);
            PresetLibrary::setFavorite ("factory:Slow Dusk", true);
            ctx.check (PresetLibrary::isFavorite (ref2.key()) && PresetLibrary::isFavorite ("factory:Slow Dusk") && ! PresetLibrary::isFavorite ("factory:Ashes"), "Favoriten merken");
            PresetLibrary::setFavorite ("factory:Slow Dusk", false);
            ctx.check (! PresetLibrary::isFavorite ("factory:Slow Dusk"), "Favorit entfernen");

            const auto derr = PresetLibrary::remove (ref2);
            int userCount = 0;
            for (const auto& r : PresetLibrary::all()) userCount += ! r.factory;
            ctx.check (derr.isEmpty() && userCount == 0, "loeschen " + derr);

            // kaputte Datei im Ordner: wird übersprungen
            dir.getChildFile ("Pads").createDirectory();
            dir.getChildFile ("Pads").getChildFile ("Broken.json").replaceWithText ("{ this is not json");
            int n = 0;
            for (const auto& r : PresetLibrary::all()) n += ! r.factory;
            ctx.check (n == 0, "kaputte Preset-Datei wird uebersprungen");
        }
        PresetLibrary::setUserRootForTests ({});
        dir.deleteRecursively();

        // Weiterblättern läuft über alle Presets und wieder zum Anfang
        {
            auto p = makeProc (SR, 512);
            p->applyFactoryPreset (0);
            const auto first = p->getPresetKey();
            juce::StringArray seen;
            for (int i = 0; i < list.size(); ++i) { seen.addIfNotAlreadyThere (p->getPresetKey()); p->stepPreset (1); for (int k = 0; k < 20; ++k) { render (*p, {}, SR, 0.01, 512); callTimer (*p); } }
            ctx.check (seen.size() == list.size() && p->getPresetKey() == first, "Pfeiltasten: alle " + juce::String (seen.size()) + " Presets, dann wieder das erste");
        }

        // Umschalten während Töne klingen: kurzes Ausblenden, kein Knacken, danach das neue Preset
        {
            auto p = makeProc (SR, 128);
            usePreset (*p, "Moonlit Pad");
            juce::AudioBuffer<float> all (2, 0);
            int blocks = 0, switchedAt = -1;
            auto b = render (*p, { on (SR, 0.0, 48, 0.9f), on (SR, 0.0, 55, 0.9f), on (SR, 0.0, 63, 0.9f) }, SR, 3.0, 128, [&] (int)
            {
                ++blocks;
                if (blocks == 600) p->requestPreset (list.getReference (PresetLibrary::indexOf ("Night Organ")), "factory:Night Organ");
                if (blocks % 3 == 0) callTimer (*p);
                if (switchedAt < 0 && p->getPresetName() == "Night Organ") switchedAt = blocks;
            });
            const float jump = maxJump (b);
            float typical = 0.f;
            {
                auto q = makeProc (SR, 128);
                usePreset (*q, "Moonlit Pad");
                typical = maxJump (render (*q, { on (SR, 0.0, 48, 0.9f), on (SR, 0.0, 55, 0.9f), on (SR, 0.0, 63, 0.9f) }, SR, 1.6, 128));
            }
            ctx.check (switchedAt > 0 && (switchedAt - 600) * 128 < static_cast<int> (0.15 * SR), "Preset-Wechsel nach " + juce::String ((switchedAt - 600) * 128 / SR * 1000.0, 0) + " ms");
            ctx.check (jump <= typical * 1.5f + 1.0e-3f, "Preset-Wechsel ohne Knacken (groesster Sprung " + juce::String (jump, 4) + ", normal " + juce::String (typical, 4) + ")");
            ctx.check (std::abs (p->getParamReal (APadMorph) - list.getReference (PresetLibrary::indexOf ("Night Organ")).values[APadMorph]) < 0.01f, "neues Preset ist aktiv");
        }

        // Presets lassen Spielhilfen und IDEA in Ruhe
        {
            auto p = makeProc (SR, 512);
            set (*p, ScaleOn, 1.f); set (*p, ScaleRoot, 7.f); set (*p, ChordType, 3.f); set (*p, Bpm, 92.f);
            p->applyFactoryPreset (10);
            ctx.check (p->getParamReal (ScaleOn) > 0.5f && std::abs (p->getParamReal (ScaleRoot) - 7.f) < 0.01f && std::abs (p->getParamReal (ChordType) - 3.f) < 0.01f
                       && std::abs (p->getParamReal (Bpm) - 92.f) < 0.01f, "Preset-Wechsel behaelt Skala, Akkord und Tempo");
        }
    }

    //==============================================================================
    // Zustand aus Schritt 1 (Version 2: ohne Layer B, Effekte, LFOs, Spielhilfen, MIDI Learn, IDEA)
    void stateV2Tests (Ctx& ctx)
    {
        ctx.begin ("Zustand: altes Projekt (Version 2) und neue Teile");
        juce::ValueTree v2 ("AyjaxNightState");
        v2.setProperty ("stateVersion", 2, nullptr);
        v2.setProperty ("preset", "Dark Pluck", nullptr);
        auto add = [&v2] (const juce::String& id, double v)
        {
            juce::ValueTree c ("PARAM");
            c.setProperty ("id", id, nullptr);
            c.setProperty ("value", v, nullptr);
            v2.appendChild (c, nullptr);
        };
        add ("a_engine", 1.0); add ("a_pluckDamp", 52.0); add ("mood", 33.0); add ("drift_pitch", 6.0); add ("rev_mix", 41.0);
        juce::ValueTree m ("MACROS");
        juce::ValueTree e ("MAP");
        e.setProperty ("macro", "mood", nullptr); e.setProperty ("param", "a_cutoff", nullptr); e.setProperty ("depth", 0.3, nullptr); e.setProperty ("curve", 1.2, nullptr);
        m.appendChild (e, nullptr);
        v2.appendChild (m, nullptr);

        auto p = makeProc (SR, 512);
        set (*p, lp (1, AOn), 1.f); set (*p, DlyMix, 50.f); set (*p, ShimMix, 40.f);
        p->loadState (v2);
        ctx.check (std::abs (p->getParamReal (APluckDamp) - 52.f) < 0.01f && std::abs (p->getParamReal (Mood) - 33.f) < 0.01f, "Version 2: gespeicherte Werte kommen an");
        ctx.check (p->getParamReal (lp (1, AOn)) < 0.5f && p->getParamReal (DlyMix) < 0.01f && p->getParamReal (ShimMix) < 0.01f
                   && p->getParamReal (AOn) > 0.5f, "Version 2: Layer B aus, neue Effekte neutral (klingt wie in Schritt 1)");
        ctx.check (p->getMacroTable().count == 1, "Version 2: gespeicherte Makro-Tabelle");
        auto b = render (*p, { on (SR, 0.0, 60), off (SR, 0.5, 60) }, SR, 1.0, 512);
        ctx.check (allFinite (b) && rms (b) > 1.0e-4f, "Version 2: spielt");

        // aktueller Zustand: MIDI Learn, Layer B, BLEND, ATMOS kommen zurück
        p->setCcMapping (74, ACutoff);
        set (*p, lp (1, AOn), 1.f); set (*p, lp (1, AEngine), 5.f); set (*p, Blend, 71.f); set (*p, AtmosType, 2.f); set (*p, AtmosLevel, 33.f);
        juce::MemoryBlock mb;
        p->getStateInformation (mb);
        auto q = makeProc (SR, 512);
        q->setStateInformation (mb.getData(), static_cast<int> (mb.getSize()));
        ctx.check (q->ccForParam (ACutoff) == 74, "Version 4: MIDI-Learn-Zuordnung zurueck");
        ctx.check (q->getParamReal (lp (1, AOn)) > 0.5f && std::abs (q->getParamReal (lp (1, AEngine)) - 5.f) < 0.01f, "Version 4: Layer B (VOX) zurueck");
        ctx.check (std::abs (q->getParamReal (Blend) - 71.f) < 0.01f && std::abs (q->getParamReal (AtmosType) - 2.f) < 0.01f
                   && std::abs (q->getParamReal (AtmosLevel) - 33.f) < 0.01f, "Version 4: BLEND und ATMOS zurueck");

        // Projekt aus der ersten fertigen Version (3, mit IDEA): laedt, IDEA wird verworfen, neue Teile neutral
        {
            juce::ValueTree v3 ("AyjaxNightState");
            v3.setProperty ("stateVersion", 3, nullptr);
            v3.setProperty ("preset", "Moonlit Pad", nullptr);
            auto addP = [&v3] (const juce::String& id, double val)
            {
                juce::ValueTree c ("PARAM");
                c.setProperty ("id", id, nullptr);
                c.setProperty ("value", val, nullptr);
                v3.appendChild (c, nullptr);
            };
            addP ("a_engine", 2.0); addP ("a_padMorph", 61.0); addP ("idea_style", 2.0); addP ("idea_bars", 1.0); addP ("b_on", 1.0); addP ("b_engine", 3.0);
            juce::ValueTree idea ("IDEA");
            idea.setProperty ("bars", 2, nullptr);
            v3.appendChild (idea, nullptr);
            juce::ValueTree mm ("MIDIMAP");
            juce::ValueTree cc ("CC");
            cc.setProperty ("cc", 21, nullptr); cc.setProperty ("param", "space", nullptr);
            mm.appendChild (cc, nullptr);
            v3.appendChild (mm, nullptr);
            auto r = makeProc (SR, 512);
            r->loadState (v3);
            ctx.check (std::abs (r->getParamReal (APadMorph) - 61.f) < 0.01f && r->getParamReal (lp (1, AOn)) > 0.5f
                       && std::abs (r->getParamReal (lp (1, AEngine)) - 3.f) < 0.01f && r->ccForParam (Space) == 21, "Version 3: Werte und MIDI Learn kommen an");
            ctx.check (std::abs (r->getParamReal (Blend) - 50.f) < 0.01f && r->getParamReal (AtmosType) < 0.5f, "Version 3: BLEND Mitte, ATMOS aus (klingt wie vorher)");
            ctx.check (! r->saveState().getChildWithName ("IDEA").isValid(), "Version 3: alte IDEA-Melodie wird nicht weitergetragen");
            auto b2 = render (*r, { on (SR, 0.0, 60), off (SR, 0.5, 60) }, SR, 1.0, 512);
            ctx.check (allFinite (b2) && rms (b2) > 1.0e-4f, "Version 3: spielt");
        }
    }
}

namespace test
{
    // Rohe Klangbeispiele der neuen Engines (ohne Effekte) zum Anhören/Analysieren: NightTests --engine-demo <Ordner>
    void engineDemos (Ctx& ctx, const juce::File& dir)
    {
        ctx.begin ("Engine-Beispiele -> " + dir.getFullPathName());
        dir.createDirectory();
        constexpr double sr = 48000.0;
        struct Demo { const char* name; int engine; std::vector<std::pair<int, float>> set; };
        const std::vector<Demo> demos = {
            { "keys_default", 4, {} },
            { "keys_soft", 4, { { AKeysTone, 15.f }, { AKeysWarm, 10.f } } },
            { "keys_bright", 4, { { AKeysTone, 85.f } } },
            { "vox_ah", 5, { { AVoxVowel, 0.f } } },
            { "vox_ee", 5, { { AVoxVowel, 50.f } } },
            { "vox_oo_syllable", 5, { { AVoxVowel, 100.f }, { AVoxMove, 90.f } } },
            { "vox_high_formant", 5, { { AVoxVowel, 20.f }, { AVoxFormant, 85.f } } },
            { "grain_default", 6, {} },
            { "grain_sparkle", 6, { { AGrainDensity, 15.f }, { AGrainSize, 10.f }, { AGrainSpread, 70.f } } },
            { "grain_cloud", 6, { { AGrainDensity, 90.f }, { AGrainSize, 85.f }, { AGrainSpread, 40.f } } } };
        for (const auto& d : demos)
        {
            auto p = makeProc (sr, 512);
            p->setMacroTable (MacroTable {});
            for (const auto& df : defs()) set (*p, df.index, df.def);
            set (*p, AEngine, static_cast<float> (d.engine));
            set (*p, TapeOn, 0.f); set (*p, RevOn, 1.f); set (*p, RevMix, 18.f);
            set (*p, ACutoff, 20000.f); set (*p, AFenvAmt, 0.f);
            set (*p, ASustain, 100.f); set (*p, ARelease, 800.f);
            if (d.engine == 4) { set (*p, ADecay, 20000.f); set (*p, ARelease, 2000.f); }
            for (const auto& kv : d.set) set (*p, kv.first, kv.second);
            std::vector<Ev> ev;
            const int notes[] = { 48, 60, 72, 84 };
            for (int i = 0; i < 4; ++i) { ev.push_back (on (sr, i * 1.6, notes[i], 0.8f)); ev.push_back (off (sr, i * 1.6 + 1.3, notes[i])); }
            for (int n : { 53, 56, 60, 63 }) { ev.push_back (on (sr, 6.6, n, 0.7f)); ev.push_back (off (sr, 9.0, n)); }
            auto b = render (*p, ev, sr, 11.0, 512);
            const bool ok = writeWav (dir.getChildFile (juce::String (d.name) + ".wav"), b, sr);
            ctx.check (ok && allFinite (b), juce::String (d.name) + ": Spitze " + juce::String (dB (peak (b)), 1) + " dBFS, RMS " + juce::String (dB (rms (b)), 1) + " dB");
        }
        // ATMOS allein (eine leise gehaltene Note, damit die Ebene läuft)
        for (int type = 1; type < 6; ++type)
        {
            auto p = makeProc (sr, 512);
            p->setMacroTable (MacroTable {});
            for (const auto& df : defs()) set (*p, df.index, df.def);
            set (*p, TapeOn, 0.f); set (*p, RevOn, 0.f); set (*p, ALevel, -36.f);
            set (*p, AtmosType, static_cast<float> (type)); set (*p, AtmosLevel, 100.f);
            auto b = render (*p, { on (sr, 0.0, 60, 0.5f), off (sr, 6.0, 60) }, sr, 14.0, 512);
            const bool ok = writeWav (dir.getChildFile ("atmos_" + atmosNames()[type].toLowerCase() + ".wav"), b, sr);
            const float tail = rms (b, static_cast<int> (13.5 * sr), static_cast<int> (0.5 * sr));
            ctx.check (ok && allFinite (b) && tail < 1.0e-6f, "ATMOS " + atmosNames()[type] + " (100 %): Spitze " + juce::String (dB (peak (b)), 1) + " dBFS, RMS "
                       + juce::String (dB (rms (b, static_cast<int> (1.0 * sr), static_cast<int> (4.0 * sr))), 1) + " dB, nach dem Ausklang " + juce::String (dB (tail), 1) + " dB");
        }
    }
}

namespace test
{
    namespace
    {
        constexpr double SR2 = 48000.0;
        float midiHzT (float n) { return 440.f * std::pow (2.f, (n - 69.f) / 12.f); }

        void neutral2 (Proc& p, int engine)
        {
            p.setMacroTable (MacroTable {});
            for (const auto& d : defs()) set (p, d.index, d.def);
            set (p, AEngine, static_cast<float> (engine));
            set (p, TapeOn, 0.f); set (p, RevOn, 0.f);
            set (p, DriftPitch, 0.f); set (p, DriftCutoff, 0.f); set (p, DriftPan, 0.f);
            set (p, ACutoff, 20000.f); set (p, AFenvAmt, 0.f); set (p, AKeytrack, 0.f);
        }

        float centroidOf (const juce::AudioBuffer<float>& b, int start)
        {
            int n = 0;
            const auto ps = powerSpectrum (b, -1, start, 16384, n);
            double num = 0.0, den = 0.0;
            for (size_t i = 1; i < ps.size(); ++i) { num += static_cast<double> (i) * ps[i]; den += ps[i]; }
            return static_cast<float> (num / std::max (den, 1e-20) * SR2 / n);
        }

        float bandEnergy (const juce::AudioBuffer<float>& b, int start, float lo, float hi)
        {
            int n = 0;
            const auto ps = powerSpectrum (b, -1, start, 16384, n);
            double e = 0.0;
            for (size_t i = 1; i < ps.size(); ++i)
            {
                const double f = static_cast<double> (i) * SR2 / n;
                if (f >= lo && f < hi) e += ps[i];
            }
            return static_cast<float> (10.0 * std::log10 (e + 1e-30));
        }
    }

    void v2Tests (Ctx& ctx)
    {
        ctx.begin ("v2: BLEND, KEYS, VOX, GRAIN, ATMOS, Suche");

        // BLEND: links nur A, rechts nur B, Mitte beide voll
        {
            juce::AudioBuffer<float> res[5];
            const float settings[3] = { 0.f, 50.f, 100.f };
            for (int k = 0; k < 5; ++k)
            {
                auto p = makeProc (SR2, 512);
                neutral2 (*p, 2);
                set (*p, APadMorph, 0.f); set (*p, APadUnison, 0.f); set (*p, AAttack, 5.f);
                set (*p, lp (1, AOn), k == 3 ? 0.f : 1.f); set (*p, lp (1, AEngine), 3.f); set (*p, lp (1, AAttack), 5.f);
                set (*p, lp (1, ACutoff), 20000.f); set (*p, lp (1, AFenvAmt), 0.f);
                if (k == 4) set (*p, AOn, 0.f);
                set (*p, Blend, k < 3 ? settings[k] : 50.f);
                res[k] = render (*p, { on (SR2, 0.0, 57, 0.8f) }, SR2, 1.0, 512);
            }
            auto diffDb = [] (const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b)
            {
                float d = 0.f, m = 0.f;
                for (int c = 0; c < 2; ++c)
                    for (int i = 4800; i < a.getNumSamples(); ++i) { d = std::max (d, std::abs (a.getSample (c, i) - b.getSample (c, i))); m = std::max (m, std::abs (b.getSample (c, i))); }
                return dB (d / std::max (m, 1e-9f));
            };
            ctx.check (diffDb (res[0], res[3]) < -60.f, "BLEND 0 %: nur A (" + juce::String (diffDb (res[0], res[3]), 1) + " dB Abweichung)");
            ctx.check (diffDb (res[2], res[4]) < -60.f, "BLEND 100 %: nur B (" + juce::String (diffDb (res[2], res[4]), 1) + " dB Abweichung)");
            juce::AudioBuffer<float> sum (2, res[3].getNumSamples());
            for (int c = 0; c < 2; ++c) for (int i = 0; i < sum.getNumSamples(); ++i) sum.setSample (c, i, res[3].getSample (c, i) + res[4].getSample (c, i));
            ctx.check (diffDb (res[1], sum) < -60.f, "BLEND 50 %: A und B beide voll (" + juce::String (diffDb (res[1], sum), 1) + " dB Abweichung)");
        }

        // KEYS: klingt beim Halten natürlich aus, Loslassen dämpft, Pedal hält
        {
            auto run = [] (bool release, bool pedal)
            {
                auto p = makeProc (SR2, 512);
                neutral2 (*p, 4);
                set (*p, ASustain, 100.f); set (*p, ARelease, 3000.f); set (*p, AKeysDecay, 12.f);
                std::vector<Ev> ev { on (SR2, 0.0, 60, 0.8f) };
                if (pedal) ev.insert (ev.begin(), cc (SR2, 0.0, 64, 127));
                if (release) ev.push_back (off (SR2, 1.0, 60));
                return render (*p, ev, SR2, 4.0, 512);
            };
            const auto held = run (false, false), rel = run (true, false), ped = run (true, true);
            const float a0 = dB (rms (held, static_cast<int> (0.1 * SR2), 4800)), a3 = dB (rms (held, static_cast<int> (3.0 * SR2), 4800));
            ctx.check (a0 - a3 > 8.f && a3 > -70.f, "KEYS gehalten: klingt langsam aus (" + juce::String (a0, 1) + " -> " + juce::String (a3, 1) + " dB nach 3 s)");
            const float r1 = dB (rms (rel, static_cast<int> (1.6 * SR2), 4800)), p1 = dB (rms (ped, static_cast<int> (1.6 * SR2), 4800));
            ctx.check (a0 - r1 > 40.f, "KEYS losgelassen: Dämpfer (" + juce::String (r1 - a0, 1) + " dB nach 0.6 s)");
            ctx.check (a0 - p1 < 15.f, "KEYS mit Haltepedal: klingt weiter (" + juce::String (p1 - a0, 1) + " dB nach 0.6 s)");
            // Spreizung: der 8. Teilton liegt über 8 x Grundton (steife Saite), der Grundton stimmt
            const float f0 = midiHzT (36.f);
            auto p = makeProc (SR2, 512);
            neutral2 (*p, 4);
            set (*p, AKeysDecay, 40.f); set (*p, AKeysTone, 100.f); set (*p, ADecay, 20000.f);
            auto b = render (*p, { on (SR2, 0.0, 36, 1.f) }, SR2, 6.0, 512);
            const float m1 = peakFrequency (b, -1, static_cast<int> (0.2 * SR2), 262144, SR2, f0 * 0.95f, f0 * 1.05f);
            const float m8 = peakFrequency (b, -1, static_cast<int> (0.2 * SR2), 262144, SR2, 8.f * f0 * 0.99f, 8.f * f0 * 1.03f);
            const float stretch = cents (m8, 8.f * m1);
            ctx.check (std::abs (cents (m1, f0)) < 1.f && stretch > 0.3f && stretch < 25.f, "KEYS C2: Grundton " + juce::String (cents (m1, f0), 2)
                       + " ct, 8. Teilton gespreizt um +" + juce::String (stretch, 1) + " ct (wie ein Flügel)");
        }

        // VOX: Vokal und Formant verschieben die Klangfarbe, SYLLABLE bringt einen Konsonanten
        {
            auto vox = [] (float vowel, float formant, float move)
            {
                auto p = makeProc (SR2, 512);
                neutral2 (*p, 5);
                set (*p, AVoxVowel, vowel); set (*p, AVoxFormant, formant); set (*p, AVoxMove, move); set (*p, AAttack, 1.f);
                return render (*p, { on (SR2, 0.0, 57, 0.9f) }, SR2, 1.0, 512);
            };
            const auto ah = vox (0.f, 50.f, 0.f), oo = vox (100.f, 50.f, 0.f), hi = vox (0.f, 100.f, 0.f), syl = vox (0.f, 50.f, 100.f);
            const float cAh = centroidOf (ah, 24000), cOo = centroidOf (oo, 24000), cHi = centroidOf (hi, 24000);
            ctx.check (cOo < cAh * 0.8f, "VOX: AH -> OO wird dunkler (" + juce::String (cAh, 0) + " -> " + juce::String (cOo, 0) + " Hz)");
            ctx.check (cHi > cAh * 1.15f, "VOX: FORMANT hoch = kleinere, hellere Stimme (" + juce::String (cAh, 0) + " -> " + juce::String (cHi, 0) + " Hz)");
            auto hfStart = [] (const juce::AudioBuffer<float>& b)          // Energie der Änderungen (Höhen) in den ersten 30 ms
            {
                double e = 0.0;
                for (int c = 0; c < 2; ++c)
                    for (int i = 1; i < 1440; ++i) { const double d = b.getSample (c, i) - b.getSample (c, i - 1); e += d * d; }
                return static_cast<float> (10.0 * std::log10 (e + 1e-30));
            };
            const float n0 = hfStart (ah), n1 = hfStart (syl);
            ctx.check (n1 - n0 > 6.f, "VOX: SYLLABLE beginnt mit Hauch-Konsonant (+" + juce::String (n1 - n0, 1) + " dB Hoehen in den ersten 30 ms)");
        }

        // GRAIN: SPREAD bringt Oktaven, DENSITY mehr Körner, kein Korn unter 70 Hz
        {
            auto grainR = [] (float density, float spread, int note)
            {
                auto p = makeProc (SR2, 512);
                neutral2 (*p, 6);
                set (*p, AGrainDensity, density); set (*p, AGrainSpread, spread); set (*p, AGrainSize, 50.f); set (*p, AAttack, 5.f);
                return render (*p, { on (SR2, 0.0, note, 0.9f) }, SR2, 4.0, 512);
            };
            const float f0 = midiHzT (57.f);
            const auto s0 = grainR (60.f, 0.f, 57), s1 = grainR (60.f, 30.f, 57);
            const float o0 = bandEnergy (s0, 9600, 2.f * f0 * 0.97f, 2.f * f0 * 1.03f) - bandEnergy (s0, 9600, f0 * 0.97f, f0 * 1.03f);
            const float o1 = bandEnergy (s1, 9600, 2.f * f0 * 0.97f, 2.f * f0 * 1.03f) - bandEnergy (s1, 9600, f0 * 0.97f, f0 * 1.03f);
            ctx.check (o0 < -20.f && o1 > o0 + 15.f, "GRAIN: SPREAD 0 % bleibt auf dem Ton (Oktave " + juce::String (o0, 1) + " dB), 30 % bringt Oktaven (" + juce::String (o1, 1) + " dB)");
            auto bumps = [] (const juce::AudioBuffer<float>& b)
            {
                int count = 0;
                float prev = 0.f;
                for (int s = 4800; s + 480 <= b.getNumSamples(); s += 480)
                {
                    const float r = rms (b, s, 480);
                    if (r > prev * 1.25f && r > 1.0e-4f) ++count;
                    prev = r;
                }
                return count;
            };
            const auto sparse = grainR (5.f, 30.f, 57), dense = grainR (95.f, 30.f, 57);
            ctx.check (allFinite (sparse) && allFinite (dense) && rms (dense) > rms (sparse), "GRAIN: DENSITY - dichte Wolke gleichmäßiger und voller (Pegelsprünge " + juce::String (bumps (sparse))
                       + " -> " + juce::String (bumps (dense)) + ")");
            const auto low = grainR (60.f, 60.f, 40);
            ctx.check (bandEnergy (low, 9600, 20.f, 60.f) < bandEnergy (low, 9600, 70.f, 200.f) - 20.f, "GRAIN: tiefe Oktave nie unter 70 Hz (Platz für die 808)");
        }

        // ATMOS: jede Art klingt, solange gespielt wird, und verschwindet danach; AUS = unverändert
        {
            juce::AudioBuffer<float> base;
            {
                auto p = makeProc (SR2, 512);
                neutral2 (*p, 2);
                base = render (*p, { on (SR2, 0.0, 57, 0.8f), off (SR2, 2.0, 57) }, SR2, 4.0, 512);
            }
            for (int type = 0; type < 6; ++type)
            {
                auto p = makeProc (SR2, 512);
                neutral2 (*p, 2);
                set (*p, AtmosType, static_cast<float> (type)); set (*p, AtmosLevel, 80.f);
                auto b = render (*p, { on (SR2, 0.0, 57, 0.8f), off (SR2, 2.0, 57) }, SR2, 4.0, 512);
                float d = 0.f;
                for (int c = 0; c < 2; ++c) for (int i = 0; i < b.getNumSamples(); ++i) d = std::max (d, std::abs (b.getSample (c, i) - base.getSample (c, i)));
                if (type == 0) ctx.check (d < 1.0e-7f, "ATMOS OFF: Klang unverändert");
                else
                {
                    auto after = render (*p, {}, SR2, 9.0, 512);
                    const float tail = rms (after, after.getNumSamples() - 24000, 24000);
                    ctx.check (d > 1.0e-3f && tail < 1.0e-6f && allFinite (b), "ATMOS " + atmosNames()[type] + ": hörbar beim Spielen ("
                               + juce::String (dB (d), 1) + " dB), danach still");
                }
            }
        }

        // Preset-Suche
        {
            auto p = makeProc (SR2, 512);
            ayx::gui::PresetBrowser br (*p);
            br.selectCategoryForTests (0);
            const int allN = br.numShown();
            br.searchForTests ("pad");
            const int rain = br.numShown();
            br.searchForTests ("night");
            const int keysPiano = br.numShown();
            br.searchForTests ("zzzz");
            ctx.check (allN >= 8 && rain >= 2 && rain < allN && keysPiano >= 2 && br.numShown() == 0, "Preset-Suche: alle " + juce::String (allN) + ", \"pad\" "
                       + juce::String (rain) + ", \"night\" " + juce::String (keysPiano) + ", Unsinn 0");
        }
    }
}
