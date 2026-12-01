#pragma once

#include <functional>
#include <juce_audio_utils/juce_audio_utils.h>
#include "shared/AyLookAndFeel.h"

// Kleine Tastatur im AYJAX-Look: zeigt gespielte Noten (auch aus der DAW) und lässt sich mit der Maus spielen.
// Glas-Tasten, gespielte Tasten leuchten in der Akzentfarbe. C-Tasten tragen eine kleine Oktav-Beschriftung.
namespace ayx::gui
{
    class NightKeyboard : public juce::MidiKeyboardComponent
    {
    public:
        explicit NightKeyboard (juce::MidiKeyboardState&);

        void resized() override;

        // Skala hervorheben: 0 = nicht in der Skala, 1 = in der Skala, 2 = Grundton; leer = keine Hervorhebung
        std::function<int (int note)> scaleMark;

    protected:
        void drawWhiteNote (int midiNoteNumber, juce::Graphics&, juce::Rectangle<float> area, bool isDown, bool isOver,
                            juce::Colour lineColour, juce::Colour textColour) override;
        void drawBlackNote (int midiNoteNumber, juce::Graphics&, juce::Rectangle<float> area, bool isDown, bool isOver,
                            juce::Colour noteFillColour) override;
        void drawUpDownButton (juce::Graphics&, int, int, bool, bool, bool) override {}

    private:
        const ui::Tokens& tk() const;
        const ui::Palette& pal() const;
    };
}
