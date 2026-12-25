#include "TestUtil.h"
#include "PluginEditor.h"

using namespace ayx;
using namespace ayx::params;

namespace test
{
    namespace
    {
        bool savePng (const juce::Image& img, const juce::File& f)
        {
            f.deleteFile();
            juce::PNGImageFormat png;
            auto os = f.createOutputStream();
            return os != nullptr && png.writeImageToStream (img, *os);
        }
    }

    // Rendert die Oberfläche (Hauptseite mit allen Engines, EDIT-Seiten, Browser, verschiedene Größen) als PNG und prüft das Layout.
    void shotTests (Ctx& ctx, const juce::File& dir)
    {
        ctx.begin ("Bildschirmfotos -> " + dir.getFullPathName());
        dir.createDirectory();

        auto p = makeProc (48000.0, 512);
        usePreset (*p, "Felt Night");
        std::unique_ptr<juce::AudioProcessorEditor> ed (p->createEditor());
        auto* editor = dynamic_cast<AyjaxNightEditor*> (ed.get());
        ctx.check (editor != nullptr, "Editor erzeugt");
        if (editor == nullptr) return;

        double len = 0.0;
        const auto phrase = darkPhrase (48000.0, len);

        auto shoot = [&] (const juce::String& name, float scale, bool edit, int tab = 0, bool browser = false)
        {
            editor->setScaleForTests (scale);
            editor->setEditOpenForTests (edit, tab);
            editor->setBrowserOpenForTests (browser);
            // Noten halten, damit Tastatur, Pegel und Bilder etwas zeigen
            p->keyboardState.noteOn (1, 65, 0.8f);
            p->keyboardState.noteOn (1, 72, 0.8f);
            render (*p, phrase, 48000.0, 1.2, 512);
            editor->advanceAnimationForTests (20);
            const auto problems = editor->layoutReportForTests();
            ctx.check (problems.isEmpty(), name + ": Layout sauber " + problems);
            auto img = editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.f);
            ctx.check (savePng (img, dir.getChildFile (name + ".png")), "geschrieben: " + name + ".png (" + juce::String (img.getWidth()) + "x" + juce::String (img.getHeight()) + ")");
            p->keyboardState.allNotesOff (1);
        };
        auto tryPreset = [&] (const juce::String& name) { if (PresetLibrary::indexOf (name) >= 0) usePreset (*p, name); };

        set (*p, Mood, 38.f); set (*p, Space, 64.f); set (*p, Grit, 55.f); set (*p, Motion, 47.f);
        shoot ("01_main_1.0x", 1.f, false);
        tryPreset ("Muffled Grand");
        set (*p, ScaleOn, 1.f); set (*p, ScaleRoot, 5.f); set (*p, ChordType, 3.f); set (*p, AtmosType, 1.f);
        shoot ("02_main_layers_chords_1.0x", 1.f, false);
        // die neuen Engines: TINE + VOX, GRAIN + AIR
        tryPreset ("Night Organ");
        set (*p, lp (0, AEngine), 7.f); set (*p, lp (1, AOn), 1.f); set (*p, lp (1, AEngine), 5.f); set (*p, Blend, 35.f);
        set (*p, WarpType, 2.f);
        shoot ("03_main_tine_vox_1.0x", 1.f, false);
        set (*p, lp (0, AEngine), 6.f); set (*p, lp (1, AEngine), 3.f); set (*p, Blend, 60.f); set (*p, AtmosType, 2.f);
        shoot ("04_main_grain_air_1.0x", 1.f, false);
        shoot ("05_edit_sound_a_1.0x", 1.f, true, 0);
        shoot ("06_edit_mod_1.0x", 1.f, true, 2);
        shoot ("07_edit_fx_1.0x", 1.f, true, 3);
        shoot ("08_browser_1.0x", 1.f, false, 0, true);
        tryPreset ("Trance Arp");
        set (*p, Mood, 70.f); set (*p, Space, 80.f);
        shoot ("09_main_0.75x", 0.75f, false);
        shoot ("10_main_1.5x", 1.5f, false);
        shoot ("11_edit_fx_1.5x", 1.5f, true, 3);
        editor->setBrowserOpenForTests (false);
        set (*p, ScaleOn, 0.f); set (*p, ChordType, 0.f);

        auto paintMs = [&]
        {
            editor->setScaleForTests (1.f);
            editor->setEditOpenForTests (false);
            juce::Image canvas (juce::Image::ARGB, editor->getWidth(), editor->getHeight(), true);
            const auto t0 = juce::Time::getHighResolutionTicks();
            for (int i = 0; i < 30; ++i) { editor->advanceAnimationForTests (1); juce::Graphics g (canvas); editor->paintEntireComponent (g, true); }
            return 1000.0 * juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - t0) / 30.0;
        };
        ctx.info ("vor IDEA: " + juce::String (paintMs(), 2) + " ms");

        // BODY: Korpus-Kurve und Teiltöne auf der Karte, beide Sounds
        for (const auto* nm : { "Midnight Nylon", "Amber Horns" })
        {
            editor->setEditOpenForTests (false);
            tryPreset (nm);
            shoot (juce::String (juce::String (nm) == "Midnight Nylon" ? "16_main_body_nylon_1.0x" : "17_main_body_horns_1.0x"), 1.f, false);
        }

        // IDEA: Bereich offen, Vorschau läuft (Abspielmarke), verschiedene Größen und Stile
        {
            {
                const juce::ScopedLock sl (p->ideaLock());
                ayx::idea::Settings st;
                st.root = 9; st.style = 1; st.bars = 4; st.density = 55; st.mood = ayx::idea::Mood::Dark;
                p->ideaSession().loadEntry (st, ayx::idea::Key::single (4821));
                p->ideaSession().setLocked (ayx::idea::Part::Chords, true);
                p->ideaSession().toggleFavorite();
            }
            p->publishIdea();
            editor->setIdeaOpenForTests (true);
            editor->ideaPanelForTests().refresh();
            p->setIdeaPlaying (true);
            shoot ("12_idea_trap_1.0x", 1.f, false);
            const auto seedBefore = editor->ideaPanelForTests().seedTextForTests();
            editor->ideaPanelForTests().clickNewIdeaForTests();
            ctx.check (editor->ideaPanelForTests().seedTextForTests() != seedBefore, "NEW IDEA: neuer Seed im Feld (" + seedBefore + " -> "
                       + editor->ideaPanelForTests().seedTextForTests() + ")");
            {
                const juce::ScopedLock sl (p->ideaLock());
                auto& s = p->ideaSession();
                auto st = s.settings();
                st.style = 2; st.bars = 8; st.scale = ayx::idea::Scale::Phrygian; st.root = 4;
                s.setSettings (st);
                s.track (ayx::idea::TrackMelody).mute = true;
                s.track (ayx::idea::TrackBass).octave = 1;
                s.track (ayx::idea::TrackChords).sound = "Velvet Strings";
            }
            p->publishIdea();
            editor->ideaPanelForTests().refresh();
            shoot ("13_idea_drill_8bars_0.75x", 0.75f, false);
            {
                const juce::ScopedLock sl (p->ideaLock());
                auto& s = p->ideaSession();
                auto st = s.settings();
                st.style = 0; st.bars = 2; st.scale = ayx::idea::Scale::Major; st.mood = ayx::idea::Mood::Hype;
                s.setSettings (st);
                s.track (ayx::idea::TrackMelody).mute = false;
            }
            p->publishIdea();
            editor->ideaPanelForTests().refresh();
            shoot ("14_idea_cloud_2bars_1.5x", 1.5f, false);
            p->setIdeaPlaying (false);
            render (*p, {}, 48000.0, 0.1, 512);
            editor->setIdeaOpenForTests (false);
            shoot ("15_main_after_idea_1.0x", 1.f, false);
            ctx.info ("nach IDEA: " + juce::String (paintMs(), 2) + " ms");
        }

        // Zeichenzeit pro Bild
        {
            editor->setScaleForTests (1.f);
            editor->setEditOpenForTests (false);
            juce::Image canvas (juce::Image::ARGB, editor->getWidth(), editor->getHeight(), true);
            const auto t0 = juce::Time::getHighResolutionTicks();
            const int frames = 30;
            for (int i = 0; i < frames; ++i)
            {
                editor->advanceAnimationForTests (1);
                juce::Graphics g (canvas);
                editor->paintEntireComponent (g, true);
            }
            const double ms = 1000.0 * juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - t0) / frames;
            ctx.info ("ganzes Fenster zeichnen: " + juce::String (ms, 2) + " ms pro Bild (Budget bei 30 fps: 33 ms)");
            ctx.check (ms < 15.0, "Oberflaeche zeichnet schnell genug");
        }
        ed.reset();
    }
}
