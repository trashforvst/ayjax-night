#pragma once

#include <functional>
#include <juce_audio_processors/juce_audio_processors.h>
#include "Widgets.h"

// Die Bedienelemente der v2-Oberfläche:
//   XYPad      - ein Feld, ein Punkt: X = MOOD (dunkel <-> hell), Y = SPACE (trocken <-> riesig)
//   Fader      - waagrechter Schieber mit Worten an beiden Enden (BLEND, GRIT, MOTION, STRUM ...)
//   EngineCard - Karte eines Klangs (A oder B): Engine-Wahl, ein Satz Erklärung, ein Bild, das zeigt,
//                was die drei Regler gerade tun
namespace ayx::gui
{
    //==============================================================================
    class XYPad : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        XYPad (juce::RangedAudioParameter& x, juce::RangedAudioParameter& y);

        void setLabels (juce::String left, juce::String right, juce::String bottom, juce::String top);
        void setGhost (float gx, float gy);                  // wirksame Stelle (mit Modulationsrad), 0..1; < 0 = keine
        void setActivity (float level) { activity = level; }
        void setLearning (int axis) { if (learning != axis) { learning = axis; repaint(); } }   // -1 keine, 0 X, 1 Y
        void tick (float dt);                                // Animation

        std::function<void()> onContextMenu;

        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;

        juce::RangedAudioParameter& xParam() noexcept { return px; }
        juce::RangedAudioParameter& yParam() noexcept { return py; }
        juce::Point<float> valueAt (juce::Point<float> local) const;      // für Tests: 0..1, 0..1
        juce::Rectangle<float> field() const;

    private:
        void setFrom (juce::Point<float>);
        juce::RangedAudioParameter &px, &py;
        juce::ParameterAttachment ax, ay;
        float nx = 0.5f, ny = 0.5f, ghostX = -1.f, ghostY = -1.f, activity = 0.f, glow = 0.f, time = 0.f;
        int learning = -1;
        bool dragging = false;
        juce::String lLeft, lRight, lBottom, lTop;
    };

    //==============================================================================
    class Fader : public juce::Slider
    {
    public:
        Fader (juce::RangedAudioParameter&, juce::String label, juce::String leftWord, juce::String rightWord, bool fromCentre = false);
        ~Fader() override;

        juce::RangedAudioParameter& parameter() noexcept { return param; }
        const juce::String& getLabel() const noexcept { return label; }
        void setDot (float v);                                   // wirksame Stelle (Makro-Tabelle), < 0 = keine
        void setLearning (bool on) { if (learning != on) { learning = on; repaint(); } }
        void setDimmed (bool d) { if (dimmed != d) { dimmed = d; repaint(); } }
        void resetToDefault();

        std::function<void (Fader&)> onTextEntryRequest;
        std::function<void (Fader&)> onContextMenu;

        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;

    private:
        juce::RangedAudioParameter& param;
        juce::String label, leftWord, rightWord;
        bool centre = false, learning = false, dimmed = false;
        float dot = -1.f;
        std::unique_ptr<juce::SliderParameterAttachment> attachment;
    };

    //==============================================================================
    // Werte, die die Karte für ihr Bild braucht (vom Editor aus den Parametern gelesen)
    struct EngineView
    {
        int engine = 0;
        bool on = true;
        juce::String source;                         // Name des Klangs auf diesem Sound
        float p1 = 0.5f, p2 = 0.5f, p3 = 0.5f;       // die drei Engine-Regler, 0..1
    };

    class EngineCard : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        EngineCard (int layer, juce::RangedAudioParameter& engineParam);

        void setView (const EngineView&);
        void tick (float dt, float level);
        juce::Rectangle<float> pictureArea() const;
        juce::Rectangle<float> selectorArea() const;

        static juce::String description (int engine);
        static juce::String shortName (int engine);

        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseMove (const juce::MouseEvent&) override { repaint(); }
        void mouseExit (const juce::MouseEvent&) override { repaint(); }

        float k = 1.f;
        // Klang-Wahl: die Karte fragt den aktuellen Klang ab und meldet die Wahl (Index in SourceLibrary::all())
        std::function<int (int layer)> currentSource;
        std::function<void (int layer, int index)> onPickSource;

    private:
        void step (int dir);
        void showMenu();
        void drawPicture (juce::Graphics&, juce::Rectangle<float>);

        int layer;
        juce::RangedAudioParameter& engineParam;
        EngineView view;
        float time = 0.f, level = 0.f;
    };
}
