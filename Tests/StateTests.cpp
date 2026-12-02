#include "TestUtil.h"

using namespace ayx;
using namespace ayx::params;

namespace test
{
    void stateTests (Ctx& ctx)
    {
        ctx.begin ("Zustand speichern / laden, Presets");
        const double sr = 48000.0;

        // 1) speichern -> laden -> vergleichen (Parameter, Makro-Tabelle, Preset-Name, Klang)
        {
            auto a = makeProc (sr, 512);
            usePreset (*a, "Black Ice Chime");
            set (*a, Mood, 23.f); set (*a, ACutoff, 3100.f); set (*a, AEngine, 1.f); set (*a, PolyMode, 1.f); set (*a, AOctave, -2.f);
            auto table = a->getMacroTable();
            table.set (MacroGrit, APluckPick, -0.4f, 2.f);
            a->setMacroTable (table);

            juce::MemoryBlock mb;
            a->getStateInformation (mb);
            auto b = makeProc (sr, 512);
            b->setStateInformation (mb.getData(), static_cast<int> (mb.getSize()));

            bool same = true;
            juce::String diff;
            for (const auto& d : defs())
                if (std::abs (a->getParamReal (d.index) - b->getParamReal (d.index)) > 1.0e-4f * std::max (1.f, std::abs (d.max)))
                {
                    same = false;
                    diff << d.id << " ";
                }
            ctx.check (same, "alle Parameter gleich nach dem Laden " + diff);
            ctx.check (a->getMacroTable() == b->getMacroTable(), "Makro-Tabelle gleich nach dem Laden");
            ctx.check (b->getPresetName() == "Black Ice Chime", "Preset-Name gespeichert");

            // gleicher Klang (deterministisch)
            auto fa = makeProc (sr, 512), fb = makeProc (sr, 512);
            fa->setStateInformation (mb.getData(), static_cast<int> (mb.getSize()));
            fb->setStateInformation (mb.getData(), static_cast<int> (mb.getSize()));
            double len = 0.0;
            const auto ev = darkPhrase (sr, len);
            const auto ra = render (*fa, ev, sr, 3.0, 512), rb = render (*fb, ev, sr, 3.0, 512);
            float maxDiff = 0.f;
            for (int c = 0; c < 2; ++c)
                for (int i = 0; i < ra.getNumSamples(); ++i) maxDiff = std::max (maxDiff, std::abs (ra.getSample (c, i) - rb.getSample (c, i)));
            ctx.check (maxDiff < 1.0e-6f && rms (ra) > 1.0e-3f, "geladener Zustand klingt identisch (Abweichung " + juce::String (maxDiff, 8) + ")");
        }

        // 2) simulierter alter Zustand (Version 1: ohne Makro-Tabelle, ohne DRIFT- und VEL-Parameter)
        {
            juce::ValueTree v1 ("AyjaxNightState");
            v1.setProperty ("stateVersion", 1, nullptr);
            v1.setProperty ("preset", "Old Project Sound", nullptr);
            auto add = [&v1] (const juce::String& id, double v)
            {
                juce::ValueTree c ("PARAM");
                c.setProperty ("id", id, nullptr);
                c.setProperty ("value", v, nullptr);
                v1.appendChild (c, nullptr);
            };
            add ("mood", 81.0); add ("space", 12.0); add ("a_engine", 1.0); add ("a_pluckDamp", 66.0); add ("rev_mix", 44.0);
            add ("future_param_from_v9", 3.0);         // unbekannt: muss ignoriert werden

            auto p = makeProc (sr, 512);
            usePreset (*p, "Frozen Lake");
            auto t = p->getMacroTable();
            t.set (MacroMood, AReso, 0.9f);
            p->setMacroTable (t);
            p->loadState (v1);
            ctx.check (std::abs (p->getParamReal (Mood) - 81.f) < 0.01f && std::abs (p->getParamReal (AEngine) - 1.f) < 0.01f
                       && std::abs (p->getParamReal (APluckDamp) - 66.f) < 0.01f, "Version 1: gespeicherte Werte kommen an");
            ctx.check (std::abs (p->getParamReal (DriftPitch) - def (DriftPitch).def) < 0.01f && std::abs (p->getParamReal (VelSens) - def (VelSens).def) < 0.01f,
                       "Version 1: fehlende Parameter bekommen ihren Standardwert");
            ctx.check (p->getMacroTable() == MacroTable::defaults(), "Version 1: Standard-Makro-Tabelle");
            auto b = render (*p, { on (sr, 0.0, 60), off (sr, 0.5, 60) }, sr, 1.0, 512);
            ctx.check (allFinite (b) && rms (b) > 1.0e-4f, "Version 1: spielt");

            // erneut speichern -> aktuelle Version
            const auto s2 = p->saveState();
            ctx.check (static_cast<int> (s2.getProperty ("stateVersion")) == stateVersion, "Speichern schreibt die aktuelle Version");
        }

        // 3) Müll und fremde Daten: kein Absturz, Zustand bleibt
        {
            auto p = makeProc (sr, 512);
            usePreset (*p, "Midnight Kalimba");
            const float before = p->getParamReal (APluckDamp);
            juce::Random r (3);
            for (int i = 0; i < 50; ++i)
            {
                juce::MemoryBlock junk (static_cast<size_t> (r.nextInt (2000) + 1));
                for (size_t k = 0; k < junk.getSize(); ++k) junk[k] = static_cast<char> (r.nextInt (256));
                p->setStateInformation (junk.getData(), static_cast<int> (junk.getSize()));
            }
            p->loadState (juce::ValueTree ("SomethingElse"));
            ctx.check (std::abs (p->getParamReal (APluckDamp) - before) < 0.01f, "Muell-Daten werden ignoriert");

            juce::ValueTree bad ("AyjaxNightState");
            juce::ValueTree m ("MACROS");
            juce::ValueTree e ("MAP");
            e.setProperty ("macro", "nonsense", nullptr); e.setProperty ("param", "a_cutoff", nullptr); e.setProperty ("depth", 0.5, nullptr);
            m.appendChild (e, nullptr);
            bad.appendChild (m, nullptr);
            p->loadState (bad);
            ctx.check (p->getMacroTable().count == 0, "unbekannte Makro-Eintraege werden uebersprungen");
        }

        // 4) Werkspresets
        {
            const auto& list = PresetLibrary::factory();
            ctx.check (list.size() >= 12, "Werkspresets geladen: " + juce::String (list.size()));
            juce::StringArray names;
            bool unique = true, clean = true;
            const juce::StringArray forbidden { "ufo", "type beat", "travis", "metro", "nexus", "omnisphere", "serum", "kontakt", "spitfire", "drake", "future", "rhodes", "wurli", "fender", "suitcase", "fraction" };
            for (const auto& p : list)
            {
                if (names.contains (p.name, true)) unique = false;
                names.add (p.name);
                for (const auto& f : forbidden) if (p.name.toLowerCase().contains (f)) clean = false;
            }
            ctx.check (unique, "Preset-Namen eindeutig");
            ctx.check (clean, "keine Kuenstler- oder Markennamen in Presets");
            for (const auto& p : list)
                for (const auto& f : forbidden) if (p.category.toLowerCase().contains (f)) clean = false;

            // Parser lehnt Fehler ab
            Preset tmp;
            juce::String err;
            ctx.check (! PresetLibrary::parse ("{\"name\":\"X\",\"category\":\"Bells\",\"params\":{\"nope\":1}}", tmp, err), "Parser: unbekannter Parameter wird erkannt");
            ctx.check (! PresetLibrary::parse ("{\"name\":\"X\",\"category\":\"Bells\",\"params\":{\"a_cutoff\":99999}}", tmp, err), "Parser: Wert ausserhalb wird erkannt");
            ctx.check (PresetLibrary::parse ("{\"name\":\"X\",\"category\":\"Plucks\",\"params\":{\"a_engine\":\"PLUCK\"},\"macros\":{\"mood\":{\"a_reso\":[0.2,1.5]}}}", tmp, err)
                       && tmp.macros.find (MacroMood, AReso) != nullptr, "Parser: Makro-Abweichungen werden gelesen");
        }
    }
}
