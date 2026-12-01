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

    // Rendert die Oberfläche (Standard, DETAIL offen, PLUCK, verschiedene Größen) als PNG und prüft das Layout.
    void shotTests (Ctx& ctx, const juce::File& dir)
    {
        ctx.begin ("Bildschirmfotos -> " + dir.getFullPathName());
        dir.createDirectory();

        auto p = makeProc (48000.0, 512);
        usePreset (*p, "Glass Hours");
        std::unique_ptr<juce::AudioProcessorEditor> ed (p->createEditor());
        auto* editor = dynamic_cast<AyjaxNightEditor*> (ed.get());
        ctx.check (editor != nullptr, "Editor erzeugt");
        if (editor == nullptr) return;

        double len = 0.0;
        const auto phrase = darkPhrase (48000.0, len);

        auto shoot = [&] (const juce::String& name, float scale, bool detail, int tab = 0, int layer = 0, bool browser = false)
        {
            editor->setScaleForTests (scale);
            editor->setLayerForTests (layer);
            editor->setDetailOpenForTests (detail, tab);
            editor->setBrowserOpenForTests (browser);
            // Noten halten, damit Tastatur, Pegel und Punkte etwas zeigen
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

        set (*p, Mood, 38.f); set (*p, Space, 64.f); set (*p, Grit, 55.f); set (*p, Motion, 47.f);
        p->newIdea();
        shoot ("01_standard_1.0x", 1.f, false);
        shoot ("02_detail_mod_1.0x", 1.f, true, 0);
        shoot ("03_detail_fx_1.0x", 1.f, true, 1);
        usePreset (*p, "Bell Over Fog");
        set (*p, ScaleOn, 1.f); set (*p, ScaleRoot, 5.f); set (*p, ChordType, 3.f);
        shoot ("04_layers_A_1.0x", 1.f, false, 0, 0);
        shoot ("05_layers_B_pad_1.0x", 1.f, false, 0, 1);
        usePreset (*p, "Choir Of Ghosts");
        shoot ("06_air_1.0x", 1.f, false);
        shoot ("07_browser_1.0x", 1.f, false, 0, 0, true);
        usePreset (*p, "Ghost Harp");
        set (*p, Mood, 70.f); set (*p, Space, 80.f);
        shoot ("08_pluck_0.75x", 0.75f, false);
        shoot ("09_detail_fx_1.5x", 1.5f, true, 1);
        editor->setBrowserOpenForTests (false);
        set (*p, ScaleOn, 0.f); set (*p, ChordType, 0.f);

        // Zeichenzeit pro Bild
        {
            editor->setScaleForTests (1.f);
            editor->setDetailOpenForTests (false);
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
