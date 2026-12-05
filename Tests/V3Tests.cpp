// v3: TINE (E-Piano), Pitch-Hüllkurve, WARP-Effekte
#include "TestUtil.h"
#include "engines/TineEngine.h"
#include "ui/PresetBrowser.h"
#include "presets/SourceLibrary.h"
#include <cstring>

namespace test
{
    namespace
    {
        using namespace ayx;
        using namespace ayx::params;
        constexpr double SR3 = 48000.0;

        void clean (Proc& p, int engine)
        {
            p.setMacroTable (MacroTable {});
            for (const auto& d : defs()) set (p, d.index, d.def);
            set (p, AEngine, static_cast<float> (engine));
            set (p, TapeOn, 0.f); set (p, RevOn, 0.f); set (p, TapeNoise, 0.f);
            set (p, DriftPitch, 0.f); set (p, DriftCutoff, 0.f); set (p, DriftPan, 0.f);
            set (p, ACutoff, 20000.f); set (p, AFenvAmt, 0.f); set (p, AKeytrack, 0.f);
            set (p, APadMorph, 0.f); set (p, APadUnison, 0.f);          // PAD = reiner Sinus
            set (p, AAttack, 1.f); set (p, ADecay, 20000.f); set (p, ASustain, 100.f); set (p, ARelease, 30.f);
        }

        // Pegel der Obertöne 2..4 relativ zum Grundton (dB)
        float overtoneDb (const juce::AudioBuffer<float>& b, float f0, double t0, double len)
        {
            int n = 0;
            const auto ps = powerSpectrum (b, 0, static_cast<int> (t0 * SR3), static_cast<int> (len * SR3), n);
            auto band = [&] (float f) { double m = 0; for (int i = static_cast<int> (f * 0.97f / SR3 * n); i <= static_cast<int> (f * 1.03f / SR3 * n); ++i) m = std::max (m, static_cast<double> (ps[static_cast<size_t> (i)])); return m; };
            const double h1 = band (f0), up = band (2 * f0) + band (3 * f0) + band (4 * f0);
            return static_cast<float> (10.0 * std::log10 ((up + 1e-30) / (h1 + 1e-30)));
        }

        float bandDb (const juce::AudioBuffer<float>& b, int ch, float f, double t0, double len)
        {
            int n = 0;
            const auto ps = powerSpectrum (b, ch, static_cast<int> (t0 * SR3), static_cast<int> (len * SR3), n);
            double m = 0, all = 0;
            for (size_t i = 1; i < ps.size(); ++i) all = std::max (all, static_cast<double> (ps[i]));
            for (int i = static_cast<int> (f * 0.98f / SR3 * n); i <= static_cast<int> (f * 1.02f / SR3 * n); ++i) m = std::max (m, static_cast<double> (ps[static_cast<size_t> (i)]));
            return static_cast<float> (10.0 * std::log10 ((m + 1e-30) / (all + 1e-30)));
        }
    }

    void v3Tests (Ctx& ctx)
    {
        ctx.begin ("v3: TINE, Pitch-Huellkurve, WARP");

        // TINE: harter Anschlag = mehr Obertöne, BARK = noch mehr; Dämpfer beim Loslassen
        {
            auto tineNote = [] (float vel, float bark)
            {
                auto p = makeProc (SR3, 512);
                clean (*p, 7);
                set (*p, ATineBark, bark); set (*p, ATineTone, 30.f); set (*p, VelSens, 0.f);
                return render (*p, { on (SR3, 0.0, 45, vel) }, SR3, 1.0, 512);
            };
            const float soft = overtoneDb (tineNote (0.3f, 35.f), 110.f, 0.05, 0.4), hard = overtoneDb (tineNote (1.f, 35.f), 110.f, 0.05, 0.4);
            const float hardBark = overtoneDb (tineNote (1.f, 100.f), 110.f, 0.05, 0.4);
            ctx.check (hard > soft + 8.f, "TINE: harter Anschlag hat mehr Obertoene (" + juce::String (soft, 1) + " -> " + juce::String (hard, 1) + " dB)");
            ctx.check (hardBark > hard + 6.f, "TINE: BARK laesst hart gespielte Toene bellen (" + juce::String (hard, 1) + " -> " + juce::String (hardBark, 1) + " dB)");

            auto p = makeProc (SR3, 512);
            clean (*p, 7);
            set (*p, ARelease, 3000.f);           // Lautstärke-Hüllkurve lang: nur der Dämpfer darf den Ton beenden
            auto b = render (*p, { on (SR3, 0.0, 57, 0.8f), off (SR3, 1.0, 57) }, SR3, 2.0, 512);
            const float held = rms (b, static_cast<int> (0.7 * SR3), 4800), after = rms (b, static_cast<int> (1.6 * SR3), 4800);
            ctx.check (dB (after) < dB (held) - 35.f, "TINE: Filzdaempfer beim Loslassen (" + juce::String (dB (held) - dB (after), 1) + " dB leiser nach 0.6 s)");
            ctx.check (TineEngine::driveFor (1.f, 1.f, 4000.f) < TineEngine::driveFor (1.f, 1.f, 200.f), "TINE: hohe Toene weniger Auslenkung (keine Spiegelfrequenzen)");
        }

        // Klaenge fuer Sound A/B (statt Instrument umschalten)
        {
            const auto& lib = SourceLibrary::all();
            const auto files = juce::File (AYJAX_SOURCE_DIR).getChildFile ("Source/presets/sources").findChildFiles (juce::File::findFiles, false, "*.json");
            ctx.check (lib.size() == files.size() && lib.size() >= 8, "Klaenge: alle Dateien geladen (" + juce::String (lib.size()) + " von " + juce::String (files.size()) + ")");
            juce::StringArray names;
            bool famOk = true;
            juce::String famText;
            for (const auto& f : SourceLibrary::families())
            {
                int c = 0;
                for (const auto& sr : lib) c += sr.family == f ? 1 : 0;
                if (c > 0) famText << f << " " << c << "  ";
            }
            for (const auto& sr : lib) names.addIfNotAlreadyThere (sr.name);
            ctx.check (famOk && names.size() == lib.size(), "Klaenge: Namen eindeutig: " + famText);

            {
                // jeder Sound jedes Werkspresets steht auch in der Klang-Liste (die Karte zeigt seinen Namen, nie "(own)")
                juce::String missing;
                const auto& plist = PresetLibrary::factory();
                for (int i = 0; i < plist.size(); ++i)
                    for (int L = 0; L < 2; ++L)
                        if ((L == 0 || plist.getReference (i).values[static_cast<size_t> (BOn)] > 0.5f) && SourceLibrary::match (plist.getReference (i).values, L) < 0)
                            missing << plist.getReference (i).name << (L == 0 ? " A " : " B ");
                ctx.check (missing.isEmpty(), "Klaenge: jeder Preset-Sound ist in der Liste " + (missing.isEmpty() ? juce::String() : "(fehlt: " + missing + ")"));
            }
            auto p = makeProc (SR3, 512);
            p->applyFactoryPreset (PresetLibrary::indexOf ("Muffled Grand"));
            ctx.check (p->getLayerSource (0) == "Muffled Grand", "Klaenge: Preset zeigt den Namen seines Klangs (" + p->getLayerSource (0) + ")");
            std::array<float, Count> before {};
            for (const auto& d : defs()) before[static_cast<size_t> (d.index)] = p->getParamReal (d.index);
            const int bell = SourceLibrary::indexOf ("Hollow Drawbar");
            p->applySource (1, bell, true);
            bool onlyB = true, fxSame = true;
            for (const auto& d : defs())
            {
                const bool inB = d.index >= BEngine && d.index < BEngine + LayerStride;
                const bool same = std::abs (p->getParamReal (d.index) - before[static_cast<size_t> (d.index)]) < 1.0e-4f;
                if (! inB && ! same) { onlyB = false; if (d.index >= TapeOn) fxSame = false; }
            }
            ctx.check (onlyB && fxSame, "Klaenge: Wahl fuer Sound B aendert nur Sound B (Effekte und Sound A bleiben)");
            ctx.check (p->getLayerSource (1) == "Hollow Drawbar" && p->getParamReal (BOn) > 0.5f
                       && std::abs (p->getParamReal (BPadMorph) - lib.getReference (bell).values[static_cast<size_t> (APadMorph - AEngine)]) < 1.0e-3f,
                       "Klaenge: Sound B ist jetzt Hollow Drawbar (an, Werte uebernommen)");
            juce::MemoryBlock mb;
            p->getStateInformation (mb);
            auto q = makeProc (SR3, 512);
            q->setStateInformation (mb.getData(), static_cast<int> (mb.getSize()));
            ctx.check (q->getLayerSource (0) == "Muffled Grand" && q->getLayerSource (1) == "Hollow Drawbar", "Klaenge: Namen kommen mit dem Projekt zurueck");
            // zwei verschiedene Klaenge klingen verschieden, im selben Preset
            auto bellPeak = [] (const juce::String& nm)
            {
                auto r = makeProc (SR3, 512);
                r->applyFactoryPreset (PresetLibrary::indexOf ("Muffled Grand"));
                r->applySource (0, SourceLibrary::indexOf (nm), true);
                return render (*r, { on (SR3, 0.0, 69, 0.8f) }, SR3, 1.0, 512);
            };
            const auto b1 = bellPeak ("Hollow Drawbar"), b2 = bellPeak ("Trance Pluck");
            float diff = 0.f;
            for (int i = 0; i < b1.getNumSamples(); ++i) diff = std::max (diff, std::abs (b1.getSample (0, i) - b2.getSample (0, i)));
            ctx.check (diff > 0.05f, "Klaenge: Hollow Drawbar und Trance Pluck klingen im selben Preset verschieden");
        }

        // Wuerfel: setzt auch das XY-Feld (MOOD x SPACE) neu, alles andere bleibt wie im Preset
        {
            juce::Random rng (1234);
            const auto& lib = PresetLibrary::factory();
            float lo = 100.f, hi = 0.f;
            int left = 0, top = 0, untouched = 0, moved = 0;
            constexpr int rolls = 400;
            for (int i = 0; i < rolls; ++i)
            {
                Preset pr = lib.getReference (i % lib.size());
                const Preset orig = pr;
                gui::PresetBrowser::rollPad (pr, rng);
                const float m = pr.values[static_cast<size_t> (Mood)], sp = pr.values[static_cast<size_t> (Space)];
                lo = std::min ({ lo, m, sp }); hi = std::max ({ hi, m, sp });
                left += m < 50.f ? 1 : 0; top += sp > 50.f ? 1 : 0;
                bool same = true;
                for (int k = 0; k < Count; ++k)
                    if (k != Mood && k != Space && std::memcmp (&pr.values[static_cast<size_t> (k)], &orig.values[static_cast<size_t> (k)], sizeof (float)) != 0) same = false;
                untouched += same ? 1 : 0;
                moved += std::abs (m - orig.values[static_cast<size_t> (Mood)]) + std::abs (sp - orig.values[static_cast<size_t> (Space)]) > 5.f ? 1 : 0;
            }
            ctx.check (lo >= 15.f && hi <= 85.f, "Wuerfel: XY-Feld bleibt zwischen 15 und 85 % (" + juce::String (lo, 1) + " .. " + juce::String (hi, 1) + ")");
            ctx.check (left > rolls / 3 && left < rolls * 2 / 3 && top > rolls / 3 && top < rolls * 2 / 3,
                       "Wuerfel: XY-Feld landet ueberall (links " + juce::String (left) + ", oben " + juce::String (top) + " von " + juce::String (rolls) + ")");
            ctx.check (untouched == rolls && moved > rolls * 8 / 10, "Wuerfel: nur MOOD und SPACE geaendert, Punkt bewegt sich sichtbar (" + juce::String (moved) + " von " + juce::String (rolls) + ")");

            auto p = makeProc (SR3, 512);
            Preset pr = lib.getReference (0);
            gui::PresetBrowser::rollPad (pr, rng);
            p->applyPreset (pr, "factory:test");
            render (*p, {}, SR3, 0.05, 512);
            ctx.check (std::abs (p->effectiveMacro (MacroMood) - pr.values[static_cast<size_t> (Mood)] * 0.01f) < 0.01f
                       && std::abs (p->effectiveMacro (MacroSpace) - pr.values[static_cast<size_t> (Space)] * 0.01f) < 0.01f,
                       "Wuerfel: Punkt im XY-Feld steht nach dem Laden an der gewuerfelten Stelle");
        }

        // Pitch-Hüllkurve: Ton startet eine Oktave tiefer und gleitet in die Stimmung
        {
            auto p = makeProc (SR3, 512);
            clean (*p, 2);
            set (*p, APitchEnv, -12.f); set (*p, APitchTime, 400.f);
            auto b = render (*p, { on (SR3, 0.0, 69, 0.8f) }, SR3, 2.0, 512);
            const float early = peakFrequency (b, 0, 0, 2048, SR3, 100.f, 1000.f);
            const float late = peakFrequency (b, 0, static_cast<int> (1.0 * SR3), 32768, SR3, 100.f, 1000.f);
            ctx.check (early < 300.f && std::abs (cents (late, 440.f)) < 3.f, "Pitch-Huellkurve: Start " + juce::String (early, 0) + " Hz, danach " + juce::String (late, 1) + " Hz");
            auto q = makeProc (SR3, 512);
            clean (*q, 2);
            auto b0 = render (*q, { on (SR3, 0.0, 69, 0.8f) }, SR3, 0.2, 512);
            ctx.check (std::abs (cents (peakFrequency (b0, 0, 0, 2048, SR3, 100.f, 1000.f), 440.f)) < 60.f, "Pitch-Huellkurve 0: Ton sofort richtig");
        }

        // WARP: jeder Effekt hörbar, sauber, und Umschalten während des Spielens ohne Aussetzer
        for (int type = 1; type < 7; ++type)
        {
            auto run = [type] (int t)
            {
                auto p = makeProc (SR3, 512);
                clean (*p, 2);
                set (*p, APadMorph, 40.f);
                set (*p, WarpType, static_cast<float> (t)); set (*p, WarpMix, 100.f); set (*p, WarpAmount, 70.f);
                set (*p, WarpSync, 1.f); set (*p, WarpDiv, 4.f); set (*p, Bpm, 140.f);
                juce::ignoreUnused (type);
                return render (*p, { on (SR3, 0.0, 57, 0.8f), on (SR3, 0.0, 64, 0.8f), off (SR3, 1.5, 57), off (SR3, 1.5, 64) }, SR3, 3.0, 512);
            };
            const auto off0 = run (0), b = run (type);
            float d = 0.f;
            for (int c = 0; c < 2; ++c) for (int i = 0; i < b.getNumSamples(); ++i) d = std::max (d, std::abs (b.getSample (c, i) - off0.getSample (c, i)));
            ctx.check (allFinite (b) && peak (b) < 0.99f && d > 0.02f, "WARP " + warpNames()[type] + ": hoerbar und sauber (Unterschied " + juce::String (dB (d), 1)
                       + " dB, Spitze " + juce::String (dB (peak (b)), 1) + " dBFS)");
            const float tail = rms (b, b.getNumSamples() - 4800, 4800);
            ctx.check (tail < 1.0e-4f, "WARP " + warpNames()[type] + ": klingt aus (" + juce::String (dB (tail), 1) + " dB)");
        }
        {
            auto p = makeProc (SR3, 256);
            clean (*p, 2);
            set (*p, WarpMix, 100.f);
            int blocks = 0;
            auto b = render (*p, { on (SR3, 0.0, 60, 0.8f) }, SR3, 4.0, 256, [&] (int)
            {
                if (++blocks % 40 == 0) set (*p, WarpType, static_cast<float> ((blocks / 40) % 7));
            });
            float worst = 0.f;
            for (int i = 2; i < b.getNumSamples(); ++i)
                worst = std::max (worst, std::abs (b.getSample (0, i) - 2.f * b.getSample (0, i - 1) + b.getSample (0, i - 2)));
            const float steady = rms (b, static_cast<int> (0.05 * SR3), 2048);
            ctx.check (allFinite (b) && worst < steady * 0.5f, "WARP umschalten waehrend des Spielens ohne Knacken (groesster Sprung "
                       + juce::String (worst / std::max (steady, 1e-9f), 3) + " x Effektivwert)");
        }

        // SHIFT: 440 Hz -> links nach oben, rechts nach unten (AMOUNT 50 % = 106 Hz)
        {
            auto p = makeProc (SR3, 512);
            clean (*p, 2);
            set (*p, WarpType, 5.f); set (*p, WarpMix, 100.f); set (*p, WarpAmount, 50.f);
            auto b = render (*p, { on (SR3, 0.0, 69, 0.8f) }, SR3, 1.5, 512);
            const float fl = peakFrequency (b, 0, static_cast<int> (0.3 * SR3), 32768, SR3, 100.f, 1000.f);
            const float fr = peakFrequency (b, 1, static_cast<int> (0.3 * SR3), 32768, SR3, 100.f, 1000.f);
            ctx.check (std::abs (fl - 545.f) < 3.f && std::abs (fr - 335.f) < 3.f, "SHIFT: 440 Hz -> links " + juce::String (fl, 1) + " Hz, rechts " + juce::String (fr, 1) + " Hz");
            ctx.check (bandDb (b, 0, 440.f, 0.3, 0.68) < -30.f, "SHIFT: Originalton verschwunden (" + juce::String (bandDb (b, 0, 440.f, 0.3, 0.68), 1) + " dB)");
        }

        // RING: 440 Hz mit Träger 240 Hz -> 200 und 680 Hz, nichts bei 440
        {
            auto p = makeProc (SR3, 512);
            clean (*p, 2);
            set (*p, WarpType, 3.f); set (*p, WarpMix, 100.f); set (*p, WarpAmount, 100.f * std::log2 (8.f) / 6.5f);
            set (*p, WarpSync, 0.f); set (*p, WarpRate, 0.02f);
            auto b = render (*p, { on (SR3, 0.0, 69, 0.8f) }, SR3, 1.0, 512);
            const float lo = bandDb (b, 0, 200.f, 0.2, 0.68), hi = bandDb (b, 0, 680.f, 0.2, 0.68), mid = bandDb (b, 0, 440.f, 0.2, 0.68);
            ctx.check (lo > -3.f && hi > -3.f && mid < -25.f, "RING: Seitenbaender 200 Hz " + juce::String (lo, 1) + " dB, 680 Hz " + juce::String (hi, 1) + " dB, 440 Hz " + juce::String (mid, 1) + " dB");
        }

        // STUTTER: 120 BPM, 1/8 = 0.25 s, AMOUNT 100 % -> das erste Stück wird wiederholt, nach 3 Wiederholungen ein frisches Stück
        {
            auto p = makeProc (SR3, 512);
            clean (*p, 2);
            set (*p, Bpm, 120.f);
            set (*p, WarpType, 6.f); set (*p, WarpMix, 100.f); set (*p, WarpAmount, 100.f); set (*p, WarpSync, 1.f); set (*p, WarpDiv, 3.f);
            auto b = render (*p, { on (SR3, 0.0, 69, 0.8f), off (SR3, 0.25, 69), on (SR3, 0.25, 72, 0.8f) }, SR3, 1.5, 512);
            const float rep = peakFrequency (b, 0, static_cast<int> (0.3 * SR3), 8192, SR3, 300.f, 700.f);
            const float fresh = peakFrequency (b, 0, static_cast<int> (1.02 * SR3), 8192, SR3, 300.f, 700.f);
            ctx.check (std::abs (cents (rep, 440.f)) < 20.f, "STUTTER: zweites Stueck wiederholt das erste (" + juce::String (rep, 1) + " Hz statt 523 Hz)");
            ctx.check (std::abs (cents (fresh, 523.25f)) < 20.f, "STUTTER: nach drei Wiederholungen wieder frisch (" + juce::String (fresh, 1) + " Hz)");
        }
    }
}
