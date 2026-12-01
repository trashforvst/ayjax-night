#include "Widgets.h"

namespace ayx::gui
{
    namespace
    {
        constexpr float knobStart = juce::MathConstants<float>::pi * 1.25f;     // 7:30 Uhr
        constexpr float knobEnd   = juce::MathConstants<float>::pi * 2.75f;     // 4:30 Uhr

        juce::Point<float> polar (juce::Point<float> c, float r, float a) { return { c.x + std::sin (a) * r, c.y - std::cos (a) * r }; }

        juce::Path arc (juce::Point<float> c, float r, float a0, float a1)
        {
            juce::Path p;
            p.addCentredArc (c.x, c.y, r, r, 0.f, std::min (a0, a1), std::max (a0, a1), true);
            return p;
        }

        // Ursprung des Wertbogens: bei Reglern mit Standard in der Mitte (Versatz, dB) von dort aus
        float originProportion (const juce::Slider& s)
        {
            const float def = static_cast<float> (s.getProperties().getWithDefault ("defaultProp", 0.0));
            return (def > 0.05f && def < 0.95f) ? def : 0.f;
        }
    }

    void drawCaps (juce::Graphics& g, const juce::String& text, juce::Rectangle<float> r, float size, juce::Colour c, juce::Justification j, ui::Weight w)
    {
        g.setFont (ui::font (size, w, ui::trackCaps));
        g.setColour (c);
        g.drawText (text, r, j, false);
    }

    //==============================================================================
    NightLookAndFeel::NightLookAndFeel()
    {
        setColour (juce::TooltipWindow::textColourId, juce::Colours::white);
    }

    void NightLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float start, float end, juce::Slider& s)
    {
        const juce::Rectangle<float> r (static_cast<float> (x), static_cast<float> (y), static_cast<float> (w), static_cast<float> (h));
        if (s.getProperties().contains ("big")) drawBigKnob (g, r, pos, start, end, s);
        else drawSmallKnob (g, r, pos, start, end, s);
    }

    void NightLookAndFeel::drawSmallKnob (juce::Graphics& g, juce::Rectangle<float> r, float pos, float start, float end, juce::Slider& s)
    {
        const auto& t = tk();
        const float d = std::min (r.getWidth(), r.getHeight());
        const float k = d / 52.f;
        const auto c = r.getCentre();
        const float R = d * 0.5f - 3.f * k;
        const bool hot = s.isMouseOverOrDragging();
        const float angle = start + pos * (end - start);

        // Spur
        g.setColour (juce::Colours::white.withAlpha (hot ? 0.16f : 0.10f));
        g.strokePath (arc (c, R, start, end), juce::PathStrokeType (std::max (1.f, 1.4f * k), juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // Wertbogen ab Ursprung
        const float o = originProportion (s);
        const float a0 = start + o * (end - start);
        if (std::abs (angle - a0) > 0.01f)
        {
            g.setColour (t.accent.withAlpha (0.22f));
            g.strokePath (arc (c, R, a0, angle), juce::PathStrokeType (5.f * k, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setColour (t.accent);
            g.strokePath (arc (c, R, a0, angle), juce::PathStrokeType (2.2f * k, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        if (o > 0.f)
        {
            const auto m0 = polar (c, R + 2.5f * k, a0), m1 = polar (c, R + 5.f * k, a0);
            g.setColour (t.lineMid);
            g.drawLine ({ m0, m1 }, std::max (1.f, k));
        }

        // Körper: dunkle Scheibe mit weichem Licht von oben links
        const float br = R * 0.74f;
        juce::ColourGradient body (juce::Colour (0xff2c2f36), c.x - br * 0.5f, c.y - br * 0.7f, juce::Colour (0xff0a0b0d), c.x + br * 0.4f, c.y + br, true);
        g.setGradientFill (body);
        g.fillEllipse (c.x - br, c.y - br, br * 2.f, br * 2.f);
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.drawEllipse (c.x - br, c.y - br, br * 2.f, br * 2.f, std::max (1.f, 1.2f * k));
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.18f), c.x, c.y - br, juce::Colours::white.withAlpha (0.f), c.x, c.y + br * 0.2f, false));
        g.drawEllipse (c.x - br + 0.5f, c.y - br + 0.5f, br * 2.f - 1.f, br * 2.f - 1.f, std::max (1.f, 0.9f * k));

        // Zeiger
        g.setColour (s.isEnabled() ? t.textHi : t.textOff);
        g.drawLine ({ polar (c, br * 0.30f, angle), polar (c, br * 0.86f, angle) }, std::max (1.25f, 1.8f * k));

        // Anzeigepunkt: wo der Klang gerade steht (DEPTH + dieser Regler)
        if (s.getProperties().contains ("modv"))
        {
            const float mv = juce::jlimit (0.f, 1.f, static_cast<float> (s.getProperties()["modv"]));
            const auto p = polar (c, R, start + mv * (end - start));
            const float dr = 2.6f * k;
            g.setColour (juce::Colours::black.withAlpha (0.7f));
            g.fillEllipse (p.x - dr - k, p.y - dr - k, (dr + k) * 2.f, (dr + k) * 2.f);
            g.setColour (t.textHi);
            g.fillEllipse (p.x - dr, p.y - dr, dr * 2.f, dr * 2.f);
        }

        if (ui::focusVisible() && s.hasKeyboardFocus (false))
            ui::drawFocusMark (g, r, t, k);
    }

    void NightLookAndFeel::drawBigKnob (juce::Graphics& g, juce::Rectangle<float> r, float pos, float start, float end, juce::Slider& s)
    {
        const auto& t = tk();
        const auto& pal = getPalette();
        const float d = std::min (r.getWidth(), r.getHeight());
        const float k = d / 220.f;
        const auto c = r.getCentre();
        const float R = d * 0.5f - 16.f * k;
        const float th = 10.f * k;
        const float angle = start + pos * (end - start);

        // Hof: weiches Licht in der Akzentfarbe, stärker mit DEPTH
        {
            juce::ColourGradient halo (pal.a.withAlpha (0.10f + 0.14f * pos), c.x, c.y, pal.a.withAlpha (0.f), c.x + R * 1.25f, c.y, true);
            g.setGradientFill (halo);
            g.fillEllipse (c.x - R * 1.25f, c.y - R * 1.25f, R * 2.5f, R * 2.5f);
        }

        // Spur
        g.setColour (juce::Colours::white.withAlpha (0.07f));
        g.strokePath (arc (c, R, start, end), juce::PathStrokeType (th, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // Wertbogen mit Glühen
        if (pos > 0.002f)
        {
            const auto a = arc (c, R, start, angle);
            g.setColour (pal.a.withAlpha (0.07f));
            g.strokePath (a, juce::PathStrokeType (th * 3.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setColour (pal.a.withAlpha (0.14f));
            g.strokePath (a, juce::PathStrokeType (th * 1.9f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            const auto p0 = polar (c, R, start), p1 = polar (c, R, angle);
            g.setGradientFill (juce::ColourGradient (pal.b.interpolatedWith (pal.a, 0.35f), p0.x, p0.y, pal.a.brighter (0.25f), p1.x, p1.y, false));
            g.strokePath (a, juce::PathStrokeType (th, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            const auto e = polar (c, R, angle);
            g.setColour (juce::Colours::white.withAlpha (0.9f));
            g.fillEllipse (e.x - th * 0.32f, e.y - th * 0.32f, th * 0.64f, th * 0.64f);
        }

        // innere Scheibe
        const float ir = R - th * 1.2f;
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff15171b), c.x, c.y - ir, juce::Colour (0xff050506), c.x, c.y + ir, false));
        g.fillEllipse (c.x - ir, c.y - ir, ir * 2.f, ir * 2.f);
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.14f), c.x, c.y - ir, juce::Colours::white.withAlpha (0.f), c.x, c.y, false));
        g.drawEllipse (c.x - ir, c.y - ir, ir * 2.f, ir * 2.f, std::max (1.f, 1.1f * k));

        // Zahl + Beschriftung
        const int pct = juce::roundToInt (s.getValue());
        const juce::String num (pct);
        const auto numFont = ui::font (52.f * k, ui::Regular);
        const float nw = ui::textWidth (numFont, num);
        const auto pctFont = ui::font (17.f * k, ui::Medium);
        const float pw = ui::textWidth (pctFont, "%");
        const float x0 = c.x - (nw + pw + 2.f * k) * 0.5f;
        g.setColour (t.textHi);
        g.setFont (numFont);
        g.drawText (num, juce::Rectangle<float> (x0, c.y - 38.f * k, nw + 2.f, 56.f * k), juce::Justification::centredLeft, false);
        g.setFont (pctFont);
        g.setColour (t.text);
        g.drawText ("%", juce::Rectangle<float> (x0 + nw + 2.f * k, c.y - 30.f * k, pw + 2.f, 20.f * k), juce::Justification::centredLeft, false);

        drawCaps (g, s.getProperties().getWithDefault ("caption", "DEPTH").toString(), { c.x - 60.f * k, c.y + 22.f * k, 120.f * k, 16.f * k }, 12.f * k, t.text,
                  juce::Justification::centred, ui::SemiBold);

        if (ui::focusVisible() && s.hasKeyboardFocus (false))
            ui::drawFocusMark (g, r.withSizeKeepingCentre (ir * 2.f, ir * 2.f), t, k);
    }

    juce::Rectangle<int> NightLookAndFeel::getTooltipBounds (const juce::String& text, juce::Point<int> pos, juce::Rectangle<int> parent)
    {
        const auto f = ui::font (12.5f, ui::Regular);
        const int maxW = 280;
        juce::AttributedString as;
        as.append (text, f, juce::Colours::white);
        as.setWordWrap (juce::AttributedString::byWord);
        juce::TextLayout tl;
        tl.createLayout (as, static_cast<float> (maxW));
        const int w = juce::roundToInt (tl.getWidth()) + 24, h = juce::roundToInt (tl.getHeight()) + 16;
        return juce::Rectangle<int> (pos.x > parent.getCentreX() ? pos.x - (w + 12) : pos.x + 14,
                                     pos.y > parent.getCentreY() ? pos.y - (h + 8) : pos.y + 18, w, h).constrainedWithin (parent);
    }

    void NightLookAndFeel::drawTooltip (juce::Graphics& g, const juce::String& text, int w, int h)
    {
        const auto& t = tk();
        const auto r = juce::Rectangle<float> (0.f, 0.f, static_cast<float> (w), static_cast<float> (h));
        g.setColour (t.ground.darker (0.4f).withAlpha (0.97f));
        g.fillRoundedRectangle (r, 7.f);
        g.setColour (juce::Colours::white.withAlpha (0.12f));
        g.drawRoundedRectangle (r.reduced (0.5f), 7.f, 1.f);
        juce::AttributedString as;
        as.append (text, ui::font (12.5f, ui::Regular), t.text);
        as.setWordWrap (juce::AttributedString::byWord);
        juce::TextLayout tl;
        tl.createLayout (as, r.getWidth() - 24.f);
        tl.draw (g, r.reduced (12.f, 8.f));
    }

    void NightLookAndFeel::getIdealPopupMenuItemSize (const juce::String& text, bool isSeparator, int, int& iw, int& ih)
    {
        if (isSeparator) { iw = 50; ih = juce::roundToInt (9.f * menuScale); return; }
        iw = juce::roundToInt (ui::textWidth (getPopupMenuFont(), text) + 56.f * menuScale);
        ih = juce::roundToInt (28.f * menuScale);
    }

    void NightLookAndFeel::drawPopupMenuSectionHeader (juce::Graphics& g, const juce::Rectangle<int>& area, const juce::String& text)
    {
        drawCaps (g, text.toUpperCase(), area.toFloat().withTrimmedLeft (14.f * menuScale), 10.5f * menuScale, tk().textLo, juce::Justification::centredLeft, ui::SemiBold);
    }

    void NightLookAndFeel::drawPopupMenuItem (juce::Graphics& g, const juce::Rectangle<int>& area, bool isSeparator, bool isActive, bool isHighlighted,
                                               bool isTicked, bool hasSubMenu, const juce::String& text, const juce::String& shortcut,
                                               const juce::Drawable*, const juce::Colour*)
    {
        const auto& t = tk();
        const float s = menuScale;
        auto r = area.toFloat();
        if (isSeparator)
        {
            g.setColour (t.hairline);
            g.fillRect (r.getX() + 12.f * s, r.getCentreY(), r.getWidth() - 24.f * s, 1.f);
            return;
        }
        if (isHighlighted && isActive)
        {
            g.setColour (t.accentFill.withMultipliedAlpha (1.4f));
            g.fillRoundedRectangle (r.reduced (4.f * s, 1.f), 5.f * s);
        }
        if (isTicked)
        {
            g.setColour (t.accent);
            g.fillEllipse (r.getX() + 12.f * s, r.getCentreY() - 3.f * s, 6.f * s, 6.f * s);
        }
        g.setFont (getPopupMenuFont());
        g.setColour (! isActive ? t.textOff : (isHighlighted ? t.textHi : t.text));
        g.drawText (text, r.withTrimmedLeft (28.f * s).withTrimmedRight (28.f * s), juce::Justification::centredLeft, true);
        if (shortcut.isNotEmpty())
        {
            g.setFont (ui::font (11.f * s));
            g.setColour (t.textLo);
            g.drawText (shortcut, r.withTrimmedRight (14.f * s), juce::Justification::centredRight, false);
        }
        if (hasSubMenu)
            ui::drawChevron (g, { r.getRight() - 14.f * s, r.getCentreY() }, 7.f * s, 1, t.icon, std::max (1.f, 1.2f * s));
    }

    //==============================================================================
    Knob::Knob (juce::RangedAudioParameter& p, Style st) : param (p), knobStyle (st)
    {
        setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        setRotaryParameters (knobStart, knobEnd, true);
        setVelocityBasedMode (false);
        setMouseDragSensitivity (st == Style::Big ? 320 : 200);
        setScrollWheelEnabled (true);
        if (st == Style::Big) getProperties().set ("big", true);
        attachment = std::make_unique<juce::SliderParameterAttachment> (p, *this, nullptr);
        getProperties().set ("defaultProp", static_cast<double> (p.getDefaultValue()));
        setPopupMenuEnabled (false);
    }

    Knob::~Knob() { attachment.reset(); }

    void Knob::setDot (float v)
    {
        if (v < 0.f) { if (getProperties().contains ("modv")) { getProperties().remove ("modv"); repaint(); } return; }
        const double old = getProperties().getWithDefault ("modv", -1.0);
        if (std::abs (old - static_cast<double> (v)) > 0.002) { getProperties().set ("modv", static_cast<double> (v)); repaint(); }
    }

    void Knob::resetToDefault()
    {
        param.beginChangeGesture();
        param.setValueNotifyingHost (param.getDefaultValue());
        param.endChangeGesture();
    }

    void Knob::mouseDown (const juce::MouseEvent& e)
    {
        if (e.mods.isPopupMenu())
        {
            // Rechtsklick: Menü (Reset, MIDI Learn) - ohne Menü direkt zurück auf den Standardwert
            if (onContextMenu) onContextMenu (*this);
            else resetToDefault();
            return;
        }
        juce::Slider::mouseDown (e);
    }

    void Knob::mouseDoubleClick (const juce::MouseEvent&)
    {
        if (onTextEntryRequest) onTextEntryRequest (*this);
    }

    juce::String Knob::valueText() const { return param.getCurrentValueAsText(); }

    juce::Rectangle<int> Knob::dialBounds() const
    {
        if (knobStyle == Style::Big) return getLocalBounds();
        const int d = std::min (getWidth(), juce::roundToInt (static_cast<float> (getHeight()) * 0.56f));
        return { (getWidth() - d) / 2, 0, d, d };
    }

    // Kleiner Regler: Drehknopf oben, darunter NAME und Wert
    void Knob::paint (juce::Graphics& g)
    {
        const auto dial = dialBounds();
        const auto rp = getRotaryParameters();
        getLookAndFeel().drawRotarySlider (g, dial.getX(), dial.getY(), dial.getWidth(), dial.getHeight(),
                                           static_cast<float> (valueToProportionOfLength (getValue())), rp.startAngleRadians, rp.endAngleRadians, *this);
        if (knobStyle == Style::Big) return;

        const auto& t = dynamic_cast<AyLookAndFeel&> (getLookAndFeel()).tk();
        const float k = static_cast<float> (dial.getWidth()) / 52.f;
        auto r = getLocalBounds().toFloat().withTop (static_cast<float> (dial.getBottom()) + 3.f * k);
        drawCaps (g, learning ? juce::String ("LEARN") : label, r.removeFromTop (14.f * k), 10.5f * k, learning ? t.accentText : (isMouseOverOrDragging() ? t.textHi : t.text),
                  juce::Justification::centredTop, ui::SemiBold);
        g.setFont (ui::value (10.5f * k));
        g.setColour (learning ? t.accentText : t.textLo);
        g.drawText (learning ? juce::String ("move a MIDI knob") : valueText(), r.removeFromTop (14.f * k), juce::Justification::centredTop, false);
        if (learning)
        {
            g.setColour (t.accent);
            g.drawEllipse (dial.toFloat().reduced (1.f), std::max (1.f, 1.5f * k));
        }
    }

    //==============================================================================
    ChoiceBox::ChoiceBox (juce::RangedAudioParameter& p, const juce::String& cap) : param (p), caption (cap)
    {
        param.addListener (this);
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }

    ChoiceBox::~ChoiceBox() { param.removeListener (this); cancelPendingUpdate(); }

    void ChoiceBox::paint (juce::Graphics& g)
    {
        const auto& t = dynamic_cast<AyLookAndFeel&> (getLookAndFeel()).tk();
        auto r = getLocalBounds().toFloat().reduced (0.5f);
        const float k = r.getHeight() / 24.f;
        const bool over = isMouseOver();
        g.setColour (over ? t.fillHover : t.fill);
        g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
        auto inner = r.reduced (10.f * k, 0.f);
        if (caption.isNotEmpty())
        {
            const auto cf = ui::caps (9.5f * k);
            const float cw = ui::textWidth (cf, caption) + 8.f * k;
            drawCaps (g, caption, inner.removeFromLeft (cw), 9.5f * k, t.textLo, juce::Justification::centredLeft, ui::SemiBold);
        }
        const float chev = 14.f * k;
        ui::drawChevron (g, { inner.getRight() - chev * 0.5f, inner.getCentreY() }, 6.f * k, 0, over ? t.iconHi : t.icon, std::max (1.f, 1.2f * k));
        inner.removeFromRight (chev);
        g.setFont (ui::font (11.f * k, ui::Medium, ui::trackLabel));
        g.setColour (t.textHi);
        g.drawFittedText (param.getCurrentValueAsText(), inner.toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
    }

    void ChoiceBox::mouseDown (const juce::MouseEvent&)
    {
        juce::PopupMenu m;
        const auto* choice = dynamic_cast<juce::AudioParameterChoice*> (&param);
        const juce::StringArray items = choice != nullptr ? choice->choices : juce::StringArray();
        const int cur = choice != nullptr ? choice->getIndex() : 0;
        for (int i = 0; i < items.size(); ++i) m.addItem (i + 1, items[i], true, i == cur);
        m.setLookAndFeel (&getLookAndFeel());
        juce::Component::SafePointer<ChoiceBox> sp (this);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMinimumWidth (getWidth()), [sp, n = items.size()] (int res)
        {
            if (sp == nullptr || res <= 0) return;
            auto& p = sp->param;
            p.beginChangeGesture();
            p.setValueNotifyingHost (p.convertTo0to1 (static_cast<float> (res - 1)));
            p.endChangeGesture();
            juce::ignoreUnused (n);
        });
    }

    //==============================================================================
    Chip::Chip (const juce::String& caption, bool lg) : juce::Button (caption), large (lg) {}

    void Chip::paintButton (juce::Graphics& g, bool over, bool down)
    {
        const auto& lf = dynamic_cast<AyLookAndFeel&> (getLookAndFeel());
        const auto& t = lf.tk();
        const auto r = getLocalBounds().toFloat().reduced (0.5f);
        const float k = r.getHeight() / (large ? 30.f : 22.f);
        const bool on = getToggleState();
        const auto acc = hasAccent ? accent : t.accent;
        const float rad = r.getHeight() * 0.5f;

        if (on)
        {
            g.setColour (acc.withAlpha (0.16f + (over ? 0.06f : 0.f)));
            g.fillRoundedRectangle (r, rad);
            g.setColour (acc.withAlpha (0.85f));
            g.drawRoundedRectangle (r.reduced (0.5f), rad, std::max (1.f, 1.1f * k));
        }
        else
        {
            g.setColour (down ? t.fillDown : (over ? t.fillHover : (large ? t.fill : juce::Colours::transparentBlack)));
            g.fillRoundedRectangle (r, rad);
        }

        const auto col = ! isEnabled() ? t.textOff : (on ? (hasAccent ? acc.interpolatedWith (juce::Colours::white, 0.35f) : t.textHi) : (over ? t.textHi : t.text));
        drawCaps (g, getButtonText(), r, (large ? 12.f : 10.5f) * k, col, juce::Justification::centred, on ? ui::SemiBold : ui::Medium);

        if (ui::focusVisible() && hasKeyboardFocus (false))
            ui::drawFocusMark (g, r, t, k);
    }

    //==============================================================================
    void Icon::paintButton (juce::Graphics& g, bool over, bool down)
    {
        const auto& lf = dynamic_cast<AyLookAndFeel&> (getLookAndFeel());
        const auto& t = lf.tk();
        const auto r = getLocalBounds().toFloat();
        const float u = std::min (r.getWidth(), r.getHeight());
        const float k = u / 28.f;
        const auto c = r.getCentre();
        const bool on = getToggleState();

        if (framed || over || down)
        {
            g.setColour (down ? t.fillDown : (over ? t.fillHover : t.fill));
            g.fillEllipse (r.withSizeKeepingCentre (u, u));
        }

        const float lw = std::max (1.f, 1.35f * k);
        auto col = ! isEnabled() ? t.textOff : (on ? t.accentText : (over ? t.iconHi : t.icon));
        g.setColour (col);
        juce::Path p;
        const juce::PathStrokeType stroke (lw, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);

        switch (kind)
        {
            case Kind::Dice:
            {
                const float d = 0.48f * u;
                g.drawRoundedRectangle (c.x - d * 0.5f, c.y - d * 0.5f, d, d, 0.11f * u, lw);
                const float pip = std::max (1.6f, 0.085f * u), o = d * 0.25f;
                const juce::Point<float> pips[5] = { { -o, -o }, { o, -o }, { 0.f, 0.f }, { -o, o }, { o, o } };
                for (const auto& pt : pips) g.fillEllipse (c.x + pt.x - pip * 0.5f, c.y + pt.y - pip * 0.5f, pip, pip);
                break;
            }
            case Kind::Power:
            {
                // An = Akzent (Effekt läuft). Aus (Bypass) = gedimmt.
                g.setColour (! getToggleState() ? t.accentText : t.textOff);
                const float rr = 0.21f * u;
                p.addCentredArc (c.x, c.y + 0.02f * u, rr, rr, 0.f, 0.75f, juce::MathConstants<float>::twoPi - 0.75f, true);
                g.strokePath (p, stroke);
                g.drawLine (c.x, c.y - 0.27f * u, c.x, c.y - 0.02f * u, lw);
                break;
            }
            case Kind::Menu:
                for (int i = -1; i <= 1; ++i) g.drawLine (c.x - 0.2f * u, c.y + static_cast<float> (i) * 0.13f * u, c.x + 0.2f * u, c.y + static_cast<float> (i) * 0.13f * u, lw);
                break;
            case Kind::Lock:
            {
                const float w = 0.34f * u, h = 0.26f * u;
                const juce::Rectangle<float> body (c.x - w * 0.5f, c.y - 0.02f * u, w, h);
                if (on) g.fillRoundedRectangle (body, 0.05f * u);
                else g.drawRoundedRectangle (body, 0.05f * u, lw);
                const float sr = w * 0.32f;
                p.startNewSubPath (c.x - sr, body.getY());
                p.lineTo (c.x - sr, body.getY() - 0.09f * u);
                p.addCentredArc (c.x, body.getY() - 0.09f * u, sr, sr, 0.f, -juce::MathConstants<float>::halfPi, juce::MathConstants<float>::halfPi);
                if (on) p.lineTo (c.x + sr, body.getY());
                else p.lineTo (c.x + sr, body.getY() - 0.12f * u);
                g.strokePath (p, stroke);
                break;
            }
            case Kind::Prev:        ui::drawChevron (g, c, 0.32f * u, 2, col, lw); break;
            case Kind::Next:        ui::drawChevron (g, c, 0.32f * u, 1, col, lw); break;
            case Kind::ChevronDown: ui::drawChevron (g, c, 0.3f * u, 0, col, lw); break;
            case Kind::ChevronUp:   ui::drawChevron (g, c, 0.3f * u, 3, col, lw); break;
        }

        if (ui::focusVisible() && hasKeyboardFocus (false))
            ui::drawFocusMark (g, r, t, k);
    }

    //==============================================================================
    void Meter::setLevel (float pl, float pr)
    {
        auto upd = [] (float& shown, float& hold, int& ht, float v)
        {
            shown = std::max (v, shown * 0.82f);              // ~30 Bilder/s: schneller Anstieg, weicher Rückfall
            if (v >= hold) { hold = v; ht = 30; }
            else if (--ht <= 0) hold *= 0.9f;
        };
        const float oldL = shownL, oldR = shownR, oh = holdL, ohr = holdR;
        upd (shownL, holdL, holdTimeL, pl);
        upd (shownR, holdR, holdTimeR, pr);
        if (std::abs (oldL - shownL) > 1.0e-4f || std::abs (oldR - shownR) > 1.0e-4f || std::abs (oh - holdL) > 1.0e-4f || std::abs (ohr - holdR) > 1.0e-4f)
            repaint();
    }

    void Meter::paint (juce::Graphics& g)
    {
        const auto& lf = dynamic_cast<AyLookAndFeel&> (getLookAndFeel());
        const auto& t = lf.tk();
        const auto& pal = lf.getPalette();
        const auto r = getLocalBounds().toFloat();
        const int segs = 22;
        const float gap = std::max (1.f, r.getHeight() * 0.006f);
        const float sh = (r.getHeight() - gap * static_cast<float> (segs - 1)) / static_cast<float> (segs);
        const float bw = (r.getWidth() - gap) * 0.5f;

        auto level = [] (float v) { return juce::jlimit (0.f, 1.f, (juce::Decibels::gainToDecibels (v, -60.f) + 48.f) / 48.f); };
        const float lv[2] = { level (shownL), level (shownR) };
        const float hv[2] = { level (holdL), level (holdR) };

        for (int ch = 0; ch < 2; ++ch)
        {
            const float x = r.getX() + static_cast<float> (ch) * (bw + gap);
            for (int i = 0; i < segs; ++i)
            {
                const float y = r.getBottom() - static_cast<float> (i + 1) * sh - static_cast<float> (i) * gap;
                const float segTop = static_cast<float> (i + 1) / static_cast<float> (segs);
                const bool lit = lv[ch] >= segTop - 0.5f / static_cast<float> (segs);
                const bool isHold = std::abs (hv[ch] - segTop) < 0.5f / static_cast<float> (segs) && hv[ch] > 0.02f;
                juce::Colour c = i >= segs - 2 ? t.signal : (i >= segs - 5 ? pal.a.interpolatedWith (juce::Colours::white, 0.45f) : pal.a);
                g.setColour (lit || isHold ? c.withAlpha (lit ? 0.92f : 0.6f) : juce::Colours::white.withAlpha (0.07f));
                g.fillRoundedRectangle (x, y, bw, sh, std::min (1.5f, sh * 0.3f));
            }
        }
    }
}
