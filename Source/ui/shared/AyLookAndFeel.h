#pragma once

#include <cmath>
#include <juce_gui_basics/juce_gui_basics.h>
#include "UiTokens.h"

// GEMEINSAME HILFSDATEI der AYJAX-Plugins (übernommen aus AYJAX Visuals, Source/AyLookAndFeel.h).
// Für Places und NIGHT: Farben kommen aus der Palette des Ortes (setPalette) statt aus einem Theme-Index.
//
// Der gemeinsame Look aller Standard-Bedienelemente. Farben, Größen und Strichstärken kommen aus UiTokens.h.
// Ein Zustand sieht überall gleich aus: Umriss = Ruhe, gefüllt = Maus darüber, kräftiger gefüllt = gedrückt,
// Akzentrand + Akzentfüllung = aktiv, vier Eckwinkel = Tastatur-Fokus, blass = ausgeschaltet.
class AyLookAndFeel : public juce::LookAndFeel_V4
{
public:
    AyLookAndFeel() { applyColours(); }

    void setPalette (const ui::Palette& p) { palette = p; applyColours(); }
    const ui::Palette& getPalette() const noexcept { return palette; }
    const ui::Tokens& tk() const { return ui::tokens (palette); }

    static juce::String spaced (const juce::String& s)
    {
        juce::String out;
        for (int i = 0; i < s.length(); ++i)
        {
            if (i > 0) out << ' ';
            out << s.substring (i, i + 1);
        }
        return out;
    }

    //==============================================================================
    // Tasten mit Text. Eigenschaft "select": Auswahlfeld (Text links, feiner Winkel rechts, optional die Mikro-Angabe "micro").
    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool highlighted, bool down) override
    {
        const auto& t = ui::tokens (palette);
        const auto r = b.getLocalBounds().toFloat();
        const float k = r.getHeight() / ui::hControl;

        if (b.getProperties().contains ("ghost"))            // Kopfzeile: nur Text; das Glas erscheint erst unter der Maus
        {
            if (highlighted || down)
            {
                g.setColour (down ? t.fillDown : t.fillHover);
                g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
            }
        }
        else
            ui::drawControlBox (g, r, b.getToggleState() && b.getClickingTogglesState(), highlighted, down, b.isEnabled(), t, k);

        if (ui::focusVisible() && b.hasKeyboardFocus (false))
            ui::drawFocusMark (g, r, t, k);
    }

    void drawButtonText (juce::Graphics& g, juce::TextButton& b, bool highlighted, bool) override
    {
        const auto& t = ui::tokens (palette);
        const auto r = b.getLocalBounds().toFloat();
        const float k = r.getHeight() / ui::hControl;
        const auto textCol = ! b.isEnabled() ? t.textOff : (highlighted ? t.textHi : t.text);

        if (b.getProperties().contains ("ghost"))
        {
            // Name der Szene, mittig, mit kleinem Winkel dahinter. Unter der Maus zusätzlich die Position "012 / 167".
            const auto font = ui::font (ui::tBody * k, ui::Medium, ui::trackCaps);
            const auto name = b.getButtonText();

            if (ghostName != name || std::abs (ghostScale - k) > 1e-4f)      // Breite nur messen, wenn sich etwas ändert
            {
                ghostName = name; ghostScale = k;
                ghostW = ui::textWidth (font, name);
            }

            const float chev = 7.f * k, gap = 7.f * k;
            const float total = std::min (r.getWidth() - 20.f * k, ghostW + gap + chev);
            const float x0 = r.getCentreX() - total * 0.5f;

            g.setFont (font);
            g.setColour (highlighted ? t.textHi : t.text);
            g.drawText (name, juce::Rectangle<float> (x0, r.getY(), total - gap - chev, r.getHeight()), juce::Justification::centredLeft, true);
            ui::drawChevron (g, { x0 + total - chev * 0.5f, r.getCentreY() + 0.5f * k }, chev, 0, highlighted ? t.iconHi : t.icon, std::max (1.f, ui::stroke * k));

            // unter der Maus: Position in der Reihenfolge der Pfeile ("012 / 167"), wenn rechts daneben Platz ist
            const auto micro = b.getProperties()["micro"].toString();
            if (highlighted && micro.isNotEmpty() && x0 + total < r.getRight() - 70.f * k)
            {
                g.setFont (ui::value (ui::tMicro * k));
                g.setColour (t.textLo);
                g.drawText (micro, r.withTrimmedRight (11.f * k), juce::Justification::centredRight, false);
            }
            return;
        }

        if (! b.getProperties().contains ("select"))
        {
            g.setColour (textCol);
            g.setFont (ui::font (ui::tSmall * k, ui::Medium, ui::trackLabel));
            g.drawText (b.getButtonText(), r.reduced (ui::sp1 * k, 0.f), juce::Justification::centred, true);
            return;
        }

        const float chevW = 20.f * k;
        auto area = r.withTrimmedLeft (ui::sp2 * k + 2.f * k).withTrimmedRight (chevW);

        g.setColour (textCol);
        g.setFont (ui::font (ui::tBody * k, ui::Medium, ui::trackLabel));
        g.drawFittedText (b.getButtonText(), area.toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);     // lange Namen etwas schmaler statt abgeschnitten

        ui::drawChevron (g, { r.getRight() - chevW * 0.5f - 1.f * k, r.getCentreY() }, 7.f * k, 0, highlighted ? t.iconHi : t.icon,
                         std::max (1.f, ui::stroke * k));
    }

    //==============================================================================
    // Schieberegler: feine Linie, gefüllt bis zum Wert, kleine senkrechte Marke
    void drawLinearSlider (juce::Graphics& g, int x, int y, int width, int height, float sliderPos,
                           float, float, juce::Slider::SliderStyle, juce::Slider& s) override
    {
        const auto& t = ui::tokens (palette);
        const float k = std::max (1.f, static_cast<float> (height) / ui::hControl);
        const float line = ui::px (k);
        const float cy = std::floor (static_cast<float> (y) + static_cast<float> (height) * 0.5f);
        const float left = static_cast<float> (x), right = static_cast<float> (x + width);

        g.setColour (t.hairline);
        g.fillRect (left, cy, right - left, line);

        g.setColour (s.isEnabled() ? t.accent : t.textOff);
        g.fillRect (left, cy, juce::jmax (0.f, sliderPos - left), line);

        const float mw = std::max (2.f, 2.f * k), mh = std::max (9.f, 11.f * k);
        g.setColour (s.isEnabled() ? t.textHi : t.textOff);
        g.fillRect (std::floor (sliderPos - mw * 0.5f), cy + line * 0.5f - mh * 0.5f, mw, mh);
    }

    // Drehregler: dünner Ring, Wertbogen in der Akzentfarbe, kurze Marke, kleiner Strich = Wert nach Doppelklick
    void drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height, float sliderPos,
                           float startAngle, float endAngle, juce::Slider& s) override
    {
        const auto& t = ui::tokens (palette);

        const float d     = static_cast<float> (juce::jmin (width, height));
        const float k     = d / 38.f;                                   // Regler sind 38 u groß
        const float cx    = static_cast<float> (x) + static_cast<float> (width) * 0.5f;
        const float cy    = static_cast<float> (y) + static_cast<float> (height) * 0.5f;
        const float arcR  = d * 0.5f - 3.5f * k;
        const float angle = startAngle + sliderPos * (endAngle - startAngle);
        const float thin  = std::max (1.f, ui::hair * k);
        const float thick = std::max (1.5f, ui::strokeBold * k);
        const bool on = s.isEnabled();

        juce::Path track;
        track.addCentredArc (cx, cy, arcR, arcR, 0.f, startAngle, endAngle, true);
        g.setColour (s.isMouseOverOrDragging() ? t.outline : t.hairline.withMultipliedAlpha (1.5f));
        g.strokePath (track, juce::PathStrokeType (thin, juce::PathStrokeType::curved, juce::PathStrokeType::butt));

        juce::Path value;
        value.addCentredArc (cx, cy, arcR, arcR, 0.f, startAngle, angle, true);
        g.setColour (on ? t.accent : t.textOff);
        g.strokePath (value, juce::PathStrokeType (thick, juce::PathStrokeType::curved, juce::PathStrokeType::butt));

        // Reset-Marke: kleiner Strich außen an der Stelle, auf die ein Doppelklick den Regler zurücksetzt
        if (s.isDoubleClickReturnEnabled())
        {
            const float defProp  = static_cast<float> (s.valueToProportionOfLength (s.getDoubleClickReturnValue()));
            const float defAngle = startAngle + defProp * (endAngle - startAngle);
            const float r0 = arcR + 1.5f * k, r1 = arcR + 3.5f * k;
            g.setColour (t.lineMid);
            g.drawLine (cx + std::sin (defAngle) * r0, cy - std::cos (defAngle) * r0,
                        cx + std::sin (defAngle) * r1, cy - std::cos (defAngle) * r1, thin);
        }

        // Mit dem Audio verknüpft: Punkt auf dem Bogen zeigt den Wert, auf den das Audio den Regler gerade schiebt
        if (s.getProperties().contains ("modv"))
        {
            const float mv = juce::jlimit (0.f, 1.f, static_cast<float> (s.getProperties()["modv"]));
            const float ma = startAngle + mv * (endAngle - startAngle);
            const float dr = juce::jmax (2.f, thick * 1.2f);
            g.setColour (t.accent);
            g.fillEllipse (cx + std::sin (ma) * arcR - dr, cy - std::cos (ma) * arcR - dr, dr * 2.f, dr * 2.f);
        }

        // Marke: kurzer Strich vom Ring nach innen
        const float m0 = arcR - 2.5f * k, m1 = arcR * 0.42f;
        g.setColour (on ? t.textHi : t.textOff);
        g.drawLine (cx + std::sin (angle) * m1, cy - std::cos (angle) * m1,
                    cx + std::sin (angle) * m0, cy - std::cos (angle) * m0, std::max (1.25f, ui::stroke * k));

        if (ui::focusVisible() && s.hasKeyboardFocus (false))
            ui::drawFocusMark (g, juce::Rectangle<float> (static_cast<float> (x), static_cast<float> (y), static_cast<float> (width), static_cast<float> (height)), t, k);
    }

    //==============================================================================
    // Schwebende Fenster (CallOutBox): Glas - durchscheinend, weicher Schimmer, feine Lichtkante, kein Schatten
    void drawCallOutBoxBackground (juce::CallOutBox& box, juce::Graphics& g, const juce::Path& path, juce::Image&) override
    {
        ui::drawGlass (g, path, box.getLocalBounds().toFloat(), ui::tokens (palette), 1.f, true);
    }

    int getCallOutBoxBorderSize (const juce::CallOutBox&) override     { return 14; }
    float getCallOutBoxCornerSize (const juce::CallOutBox&) override   { return ui::radiusPanel; }

    // Menüs und Meldungen
    juce::Font getPopupMenuFont() override               { return ui::font (ui::tBody + 1.f); }
    juce::Font getAlertWindowTitleFont() override        { return ui::display (ui::tTitle); }
    juce::Font getAlertWindowMessageFont() override      { return ui::font (ui::tBody + 1.f); }
    juce::Font getAlertWindowFont() override             { return ui::font (ui::tBody); }
    juce::Font getTextButtonFont (juce::TextButton&, int h) override { return ui::font (static_cast<float> (h) * 0.46f, ui::Medium); }

    void drawPopupMenuBackground (juce::Graphics& g, int, int) override
    {
        const auto& t = ui::tokens (palette);
        g.fillAll (t.raised);
    }

    // Textfeld: Glas-Einsatz ohne Rahmen; der Fokus zeigt sich als Akzentlinie unten
    void fillTextEditorBackground (juce::Graphics& g, int width, int height, juce::TextEditor& e) override
    {
        g.setColour (e.findColour (juce::TextEditor::backgroundColourId));
        g.fillRoundedRectangle (0.f, 0.f, static_cast<float> (width), static_cast<float> (height), std::min (ui::radius, static_cast<float> (height) * 0.3f));
    }

    void drawTextEditorOutline (juce::Graphics& g, int width, int height, juce::TextEditor& e) override
    {
        // JUCE blendet den Hinweistext aus, sobald das Feld den Fokus hat. Er soll aber stehen bleiben, bis etwas getippt wird.
        if (e.hasKeyboardFocus (false) && e.getTotalNumChars() == 0 && e.getTextToShowWhenEmpty().isNotEmpty())
        {
            g.setColour (ui::tokens (palette).textLo);
            g.setFont (e.getFont());
            auto tb = e.getLocalBounds().reduced (e.getBorder().getLeft(), e.getBorder().getTop())
                                         .withTrimmedLeft (e.getLeftIndent()).withTrimmedTop (e.getTopIndent());
            if (! tb.isEmpty())
                g.drawText (e.getTextToShowWhenEmpty(), tb,
                            e.isMultiLine() ? juce::Justification::topLeft : juce::Justification::centredLeft, true);
        }
        if (e.isEnabled() && e.hasKeyboardFocus (true) && ! e.isReadOnly())
        {
            g.setColour (e.findColour (juce::TextEditor::focusedOutlineColourId));
            g.fillRect (6, height - 2, width - 12, 2);
        }
    }

private:
    void applyColours()
    {
        const auto& t = ui::tokens (palette);

        setColour (juce::PopupMenu::backgroundColourId,            t.raised);
        setColour (juce::PopupMenu::textColourId,                  t.text);
        setColour (juce::PopupMenu::headerTextColourId,            t.textLo);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, t.accentFill.withMultipliedAlpha (1.5f));
        setColour (juce::PopupMenu::highlightedTextColourId,       t.textHi);

        setColour (juce::AlertWindow::backgroundColourId, t.raised);
        setColour (juce::AlertWindow::textColourId,       t.text);
        setColour (juce::AlertWindow::outlineColourId,    t.hairline);

        setColour (juce::TextEditor::backgroundColourId,     t.fill);
        setColour (juce::TextEditor::textColourId,           t.textHi);
        setColour (juce::TextEditor::outlineColourId,        juce::Colours::transparentBlack);
        setColour (juce::TextEditor::focusedOutlineColourId, t.accentLine);
        setColour (juce::TextEditor::highlightColourId,      t.accentFill.withMultipliedAlpha (1.6f));
        setColour (juce::TextEditor::highlightedTextColourId, t.textHi);
        setColour (juce::CaretComponent::caretColourId,      t.accent);
        setColour (juce::Label::textColourId,                t.text);
    }

    ui::Palette palette { juce::Colour (0xff050608), juce::Colour (0xff8b8d93), juce::Colour (0xfff1f2f0), juce::Colour (0xff7f8591), false };
    juce::String ghostName;                 // Zwischenspeicher für die Breite des Szenennamens in der Kopfzeile
    float ghostScale = -1.f, ghostW = 0.f;
};
