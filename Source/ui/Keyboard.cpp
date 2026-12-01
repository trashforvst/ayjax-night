#include "Keyboard.h"

namespace ayx::gui
{
    namespace
    {
        constexpr int lowestNote = 36;      // C2
        constexpr int highestNote = 96;     // C7
    }

    NightKeyboard::NightKeyboard (juce::MidiKeyboardState& s)
        : juce::MidiKeyboardComponent (s, juce::MidiKeyboardComponent::horizontalKeyboard)
    {
        setAvailableRange (lowestNote, highestNote);
        setScrollButtonsVisible (false);
        setOctaveForMiddleC (4);
        setVelocity (0.8f, true);
        setMidiChannel (1);
        setColour (juce::MidiKeyboardComponent::shadowColourId, juce::Colours::transparentBlack);
        setColour (juce::MidiKeyboardComponent::upDownButtonBackgroundColourId, juce::Colours::transparentBlack);
        setColour (juce::MidiKeyboardComponent::whiteNoteColourId, juce::Colours::transparentBlack);
        setColour (juce::MidiKeyboardComponent::keySeparatorLineColourId, juce::Colours::transparentBlack);
        setColour (juce::MidiKeyboardComponent::keyDownOverlayColourId, juce::Colours::transparentBlack);
        setColour (juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, juce::Colours::transparentBlack);
    }

    void NightKeyboard::resized()
    {
        int whites = 0;
        for (int n = lowestNote; n <= highestNote; ++n)
            if (! juce::MidiMessage::isMidiNoteBlack (n)) ++whites;
        setKeyWidth (static_cast<float> (getWidth()) / static_cast<float> (whites));
        setBlackNoteLengthProportion (0.6f);
        juce::MidiKeyboardComponent::resized();
    }

    const ui::Tokens& NightKeyboard::tk() const { return dynamic_cast<AyLookAndFeel&> (getLookAndFeel()).tk(); }
    const ui::Palette& NightKeyboard::pal() const { return dynamic_cast<AyLookAndFeel&> (getLookAndFeel()).getPalette(); }

    void NightKeyboard::drawWhiteNote (int note, juce::Graphics& g, juce::Rectangle<float> area, bool isDown, bool isOver,
                                       juce::Colour, juce::Colour)
    {
        const auto& t = tk();
        const auto r = area.reduced (1.f, 0.f).withTrimmedBottom (1.f);
        const float rad = std::min (4.f, r.getWidth() * 0.18f);

        g.setColour (juce::Colours::white.withAlpha (isDown ? 0.f : (isOver ? 0.13f : 0.075f)));
        g.fillRoundedRectangle (r, rad);

        if (isDown)
        {
            juce::ColourGradient grad (pal().a.withAlpha (0.55f), r.getCentreX(), r.getBottom(), pal().b.withAlpha (0.18f), r.getCentreX(), r.getY(), false);
            g.setGradientFill (grad);
            g.fillRoundedRectangle (r, rad);
            g.setColour (pal().a.brighter (0.4f));
            g.fillRect (r.getX() + 2.f, r.getBottom() - 3.f, r.getWidth() - 4.f, 2.f);
        }

        // feine Lichtkante oben
        g.setColour (juce::Colours::white.withAlpha (0.08f));
        g.fillRect (r.getX(), r.getY(), r.getWidth(), 1.f);

        // Skala: Töne der Tonart leicht getönt, Grundton mit Punkt
        if (scaleMark)
        {
            const int m = scaleMark (note);
            if (m > 0 && ! isDown)
            {
                g.setColour (pal().b.withAlpha (m == 2 ? 0.16f : 0.07f));
                g.fillRoundedRectangle (r, rad);
            }
            if (m == 2)
            {
                const float d = std::max (3.f, r.getWidth() * 0.16f);
                g.setColour (pal().b.withAlpha (0.9f));
                g.fillEllipse (r.getCentreX() - d * 0.5f, r.getY() + r.getHeight() * 0.42f, d, d);
            }
        }

        if (note % 12 == 0)
        {
            g.setColour (isDown ? t.textHi : t.textLo);
            g.setFont (ui::label (std::max (8.5f, r.getWidth() * 0.36f)));
            g.drawText ("C" + juce::String (note / 12 - 1), r.withTrimmedBottom (5.f).removeFromBottom (r.getWidth()), juce::Justification::centred, false);
        }
    }

    void NightKeyboard::drawBlackNote (int note, juce::Graphics& g, juce::Rectangle<float> area, bool isDown, bool isOver, juce::Colour)
    {
        const auto r = area.reduced (area.getWidth() * 0.08f, 0.f);
        const float rad = std::min (3.f, r.getWidth() * 0.2f);
        g.setColour (juce::Colour (0xff050608).withAlpha (0.96f));
        g.fillRoundedRectangle (r, rad);
        g.setColour (juce::Colours::white.withAlpha (isOver ? 0.16f : 0.08f));
        g.drawRoundedRectangle (r.reduced (0.5f), rad, 1.f);
        if (! isDown && scaleMark)
        {
            const int m = scaleMark (note);
            if (m > 0)
            {
                g.setColour (pal().b.withAlpha (m == 2 ? 0.55f : 0.25f));
                const float d = std::max (3.f, r.getWidth() * 0.28f);
                g.fillEllipse (r.getCentreX() - d * 0.5f, r.getBottom() - d * 2.2f, d, d);
            }
        }
        if (isDown)
        {
            g.setColour (pal().a.withAlpha (0.75f));
            g.fillRoundedRectangle (r.reduced (1.5f), rad);
        }
    }
}
