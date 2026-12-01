#pragma once

#include <functional>
#include <juce_audio_processors/juce_audio_processors.h>
#include "shared/AyLookAndFeel.h"

// Bedienelemente von AYJAX NIGHT. Farben, Schriften und Maße kommen aus dem gemeinsamen Design-System (shared/UiTokens.h).
namespace ayx::gui
{
    //==============================================================================
    // Look: erweitert den gemeinsamen AYJAX-Look um die NIGHT-Drehregler und Tooltips.
    class NightLookAndFeel : public AyLookAndFeel
    {
    public:
        NightLookAndFeel();

        void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&) override;

        juce::Rectangle<int> getTooltipBounds (const juce::String& text, juce::Point<int> screenPos, juce::Rectangle<int> parentArea) override;
        void drawTooltip (juce::Graphics&, const juce::String& text, int width, int height) override;

        void drawPopupMenuItem (juce::Graphics&, const juce::Rectangle<int>& area, bool isSeparator, bool isActive, bool isHighlighted,
                                bool isTicked, bool hasSubMenu, const juce::String& text, const juce::String& shortcutKeyText,
                                const juce::Drawable* icon, const juce::Colour* textColour) override;
        void drawPopupMenuSectionHeader (juce::Graphics&, const juce::Rectangle<int>&, const juce::String&) override;
        void getIdealPopupMenuItemSize (const juce::String& text, bool isSeparator, int standardMenuItemHeight, int& idealWidth, int& idealHeight) override;
        juce::Font getPopupMenuFont() override { return ui::font (13.f * menuScale, ui::Medium); }

        float menuScale = 1.f;

    private:
        void drawBigKnob (juce::Graphics&, juce::Rectangle<float>, float pos, float start, float end, juce::Slider&);
        void drawSmallKnob (juce::Graphics&, juce::Rectangle<float>, float pos, float start, float end, juce::Slider&);
    };

    //==============================================================================
    // Drehregler an einem Parameter. Rechtsklick = Standardwert, Doppelklick = Zahl eintippen.
    class Knob : public juce::Slider
    {
    public:
        enum class Style { Big, Small };

        Knob (juce::RangedAudioParameter&, Style);
        ~Knob() override;

        juce::RangedAudioParameter& parameter() noexcept { return param; }
        Style style() const noexcept { return knobStyle; }

        // Anzeigepunkt: wo der Klang gerade steht (DEPTH + Versatz), 0..1; < 0 = keiner
        void setDot (float v);
        void setLabel (const juce::String& s) { label = s; repaint(); }
        const juce::String& getLabel() const noexcept { return label; }

        std::function<void (Knob&)> onTextEntryRequest;
        std::function<void (Knob&)> onContextMenu;          // Rechtsklick: Menü (Reset, MIDI Learn); ohne Menü = Reset
        void setLearning (bool on) { if (learning != on) { learning = on; repaint(); } }
        void resetToDefault();

        void mouseDown (const juce::MouseEvent&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;
        void paint (juce::Graphics&) override;

        juce::String valueText() const;
        juce::Rectangle<int> dialBounds() const;

    private:
        juce::RangedAudioParameter& param;
        Style knobStyle;
        juce::String label;
        bool learning = false;
        std::unique_ptr<juce::SliderParameterAttachment> attachment;
    };

    //==============================================================================
    // Auswahlfeld an einem Auswahl-Parameter: zeigt den Wert, Klick öffnet die Liste
    class ChoiceBox : public juce::Component, public juce::SettableTooltipClient, private juce::AudioProcessorParameter::Listener, private juce::AsyncUpdater
    {
    public:
        ChoiceBox (juce::RangedAudioParameter&, const juce::String& caption);
        ~ChoiceBox() override;
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseEnter (const juce::MouseEvent&) override { repaint(); }
        void mouseExit (const juce::MouseEvent&) override { repaint(); }
        juce::RangedAudioParameter& parameter() noexcept { return param; }
        float menuScale = 1.f;

    private:
        void parameterValueChanged (int, float) override { triggerAsyncUpdate(); }
        void parameterGestureChanged (int, bool) override {}
        void handleAsyncUpdate() override { repaint(); }
        juce::RangedAudioParameter& param;
        juce::String caption;
    };

    //==============================================================================
    // Text-Chip (Ort-Auswahl, AUTO GAIN ...). Aktiv = Akzentfarbe.
    class Chip : public juce::Button
    {
    public:
        explicit Chip (const juce::String& caption, bool large = false);
        void setAccent (juce::Colour c) { accent = c; hasAccent = true; repaint(); }
        void paintButton (juce::Graphics&, bool over, bool down) override;

    private:
        bool large = false, hasAccent = false;
        juce::Colour accent;
    };

    //==============================================================================
    // Symbol-Taste (feine Linien wie in den Visuals)
    class Icon : public juce::Button
    {
    public:
        enum class Kind { Dice, Power, Menu, Lock, Prev, Next, ChevronDown, ChevronUp };

        explicit Icon (Kind k) : juce::Button ({}), kind (k) {}
        void setKind (Kind k) { kind = k; repaint(); }
        void setFramed (bool f) { framed = f; repaint(); }
        void paintButton (juce::Graphics&, bool over, bool down) override;

    private:
        Kind kind;
        bool framed = false;
    };

    //==============================================================================
    // Pegelanzeige: senkrechte Segmente, Spitze mit Rückfall und Haltepunkt
    class Meter : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        void setLevel (float peakL, float peakR);       // linear
        void paint (juce::Graphics&) override;

    private:
        float shownL = 0.f, shownR = 0.f, holdL = 0.f, holdR = 0.f;
        int holdTimeL = 0, holdTimeR = 0;
    };

    // Text mit Laufweite in ein Rechteck (Hilfsfunktion)
    void drawCaps (juce::Graphics&, const juce::String&, juce::Rectangle<float>, float size, juce::Colour, juce::Justification, ui::Weight = ui::Medium);
}
