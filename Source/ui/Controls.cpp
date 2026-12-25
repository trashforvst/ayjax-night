#include "Controls.h"

#include <cmath>
#include "engines/VoxEngine.h"
#include "engines/AirEngine.h"
#include "engines/GrainEngine.h"
#include "engines/TineEngine.h"
#include "engines/BodyEngine.h"
#include "presets/SourceLibrary.h"

namespace ayx::gui
{
    namespace
    {
        const ui::Tokens& tokensOf (juce::Component& c) { return dynamic_cast<AyLookAndFeel&> (c.getLookAndFeel()).tk(); }
        float frac (float x) { return x - std::floor (x); }
        constexpr float dsp_pi() { return 3.14159265f; }
    }

    //==============================================================================
    XYPad::XYPad (juce::RangedAudioParameter& x, juce::RangedAudioParameter& y)
        : px (x), py (y),
          ax (x, [this] (float v) { nx = px.convertTo0to1 (v); repaint(); }, nullptr),
          ay (y, [this] (float v) { ny = py.convertTo0to1 (v); repaint(); }, nullptr)
    {
        ax.sendInitialUpdate();
        ay.sendInitialUpdate();
        setMouseCursor (juce::MouseCursor::CrosshairCursor);
        setRepaintsOnMouseActivity (true);
    }

    void XYPad::setLabels (juce::String l, juce::String r, juce::String b, juce::String t)
    {
        lLeft = std::move (l); lRight = std::move (r); lBottom = std::move (b); lTop = std::move (t);
        repaint();
    }

    void XYPad::setGhost (float gx, float gy)
    {
        if (std::abs (gx - ghostX) > 0.003f || std::abs (gy - ghostY) > 0.003f) { ghostX = gx; ghostY = gy; repaint(); }
    }

    void XYPad::tick (float dt)
    {
        time += dt;
        glow += (std::min (1.f, activity * 3.f) - glow) * std::min (1.f, dt * 6.f);
        repaint();
    }

    juce::Rectangle<float> XYPad::field() const
    {
        const float k = static_cast<float> (getWidth()) / 364.f;
        return getLocalBounds().toFloat().reduced (22.f * k, 20.f * k);
    }

    juce::Point<float> XYPad::valueAt (juce::Point<float> p) const
    {
        const auto f = field();
        return { juce::jlimit (0.f, 1.f, (p.x - f.getX()) / f.getWidth()), juce::jlimit (0.f, 1.f, 1.f - (p.y - f.getY()) / f.getHeight()) };
    }

    void XYPad::setFrom (juce::Point<float> p)
    {
        const auto v = valueAt (p);
        ax.setValueAsPartOfGesture (px.convertFrom0to1 (v.x));
        ay.setValueAsPartOfGesture (py.convertFrom0to1 (v.y));
    }

    void XYPad::mouseDown (const juce::MouseEvent& e)
    {
        if (e.mods.isPopupMenu()) { if (onContextMenu) onContextMenu(); return; }
        dragging = true;
        ax.beginGesture(); ay.beginGesture();
        setFrom (e.position);
    }

    void XYPad::mouseDrag (const juce::MouseEvent& e) { if (dragging) setFrom (e.position); }

    void XYPad::mouseUp (const juce::MouseEvent&)
    {
        if (! dragging) return;
        dragging = false;
        ax.endGesture(); ay.endGesture();
    }

    void XYPad::mouseDoubleClick (const juce::MouseEvent&)
    {
        // zurück in die Mitte: das Preset genau so, wie es gebaut wurde
        ax.setValueAsCompleteGesture (px.convertFrom0to1 (px.getDefaultValue()));
        ay.setValueAsCompleteGesture (py.convertFrom0to1 (py.getDefaultValue()));
    }

    void XYPad::paint (juce::Graphics& g)
    {
        const auto& t = tokensOf (*this);
        const float k = static_cast<float> (getWidth()) / 364.f;
        const auto all = getLocalBounds().toFloat();
        const auto f = field();

        // Grund: tiefes Feld mit weichem Verlauf von dunkel (links unten) nach hell (rechts oben)
        ui::drawGlass (g, all, ui::radiusPanel * k, t, k);
        juce::ColourGradient wash (t.accent.withAlpha (0.02f), f.getBottomLeft(), t.accent.withAlpha (0.13f), f.getTopRight(), false);
        g.setGradientFill (wash);
        g.fillRoundedRectangle (f, 10.f * k);

        // Raster: feine Punkte, die Mitte etwas deutlicher
        for (int i = 1; i < 8; ++i)
            for (int j = 1; j < 8; ++j)
            {
                const float x = f.getX() + f.getWidth() * static_cast<float> (i) / 8.f;
                const float y = f.getY() + f.getHeight() * static_cast<float> (j) / 8.f;
                const bool mid = i == 4 && j == 4;
                g.setColour ((mid ? t.lineHi : t.gridFaint).withMultipliedAlpha (mid ? 0.7f : 1.f));
                g.fillEllipse (x - (mid ? 2.f : 1.f) * k, y - (mid ? 2.f : 1.f) * k, (mid ? 4.f : 2.f) * k, (mid ? 4.f : 2.f) * k);
            }

        // Achsen-Worte
        const float fs = 10.f * k;
        drawCaps (g, lLeft,   { all.getX(), f.getBottom() + 3.f * k, f.getWidth() * 0.5f + 22.f * k, 16.f * k }, fs, t.textLo, juce::Justification::centredLeft, ui::SemiBold);
        drawCaps (g, lRight,  { f.getCentreX(), f.getBottom() + 3.f * k, f.getWidth() * 0.5f, 16.f * k }, fs, t.textLo, juce::Justification::centredRight, ui::SemiBold);
        {
            juce::Graphics::ScopedSaveState s (g);
            g.addTransform (juce::AffineTransform::rotation (-juce::MathConstants<float>::halfPi, f.getX() - 11.f * k, f.getCentreY()));
            drawCaps (g, lBottom, { f.getX() - 11.f * k - f.getHeight() * 0.5f, f.getCentreY() - 8.f * k, f.getHeight() * 0.5f, 16.f * k }, fs, t.textLo, juce::Justification::centredLeft, ui::SemiBold);
            drawCaps (g, lTop,    { f.getX() - 11.f * k, f.getCentreY() - 8.f * k, f.getHeight() * 0.5f, 16.f * k }, fs, t.textLo, juce::Justification::centredRight, ui::SemiBold);
        }

        const juce::Point<float> p { f.getX() + nx * f.getWidth(), f.getY() + (1.f - ny) * f.getHeight() };

        // Fadenkreuz
        g.setColour (t.accent.withAlpha (0.22f));
        g.drawHorizontalLine (juce::roundToInt (p.y), f.getX(), f.getRight());
        g.drawVerticalLine (juce::roundToInt (p.x), f.getY(), f.getBottom());

        // Leuchten: wächst mit dem Pegel, Ringe laufen nach außen wenn gespielt wird
        const float base = 26.f * k * (1.f + 0.35f * glow);
        juce::ColourGradient blob (t.accent.withAlpha (0.38f + 0.3f * glow), p, t.accent.withAlpha (0.f), p.translated (base * 2.2f, 0.f), true);
        g.setGradientFill (blob);
        g.fillEllipse (juce::Rectangle<float> (base * 4.4f, base * 4.4f).withCentre (p));
        for (int r = 0; r < 3; ++r)
        {
            const float ph = frac (time * 0.35f + static_cast<float> (r) / 3.f);
            const float rad = (14.f + ph * 70.f) * k;
            g.setColour (t.accent.withAlpha ((1.f - ph) * 0.35f * glow));
            g.drawEllipse (juce::Rectangle<float> (rad * 2.f, rad * 2.f).withCentre (p), std::max (1.f, 1.2f * k));
        }

        // Geisterpunkt: wohin Modulationsrad/Aftertouch den Klang gerade schieben
        if (ghostX >= 0.f && (std::abs (ghostX - nx) > 0.01f || std::abs (ghostY - ny) > 0.01f))
        {
            const juce::Point<float> gp { f.getX() + ghostX * f.getWidth(), f.getY() + (1.f - ghostY) * f.getHeight() };
            g.setColour (t.accentText.withAlpha (0.55f));
            g.drawEllipse (juce::Rectangle<float> (12.f * k, 12.f * k).withCentre (gp), std::max (1.f, 1.2f * k));
            g.drawLine ({ p, gp }, std::max (1.f, 0.8f * k));
        }

        // der Punkt
        g.setColour (t.textHi);
        g.fillEllipse (juce::Rectangle<float> (13.f * k, 13.f * k).withCentre (p));
        g.setColour (t.accent);
        g.drawEllipse (juce::Rectangle<float> (21.f * k, 21.f * k).withCentre (p), std::max (1.f, 1.6f * k));

        // Werte
        const juce::String txt = learning == 0 ? juce::String ("LEARN X: move a MIDI knob")
                               : learning == 1 ? juce::String ("LEARN Y: move a MIDI knob")
                               : px.getName (8).toUpperCase() + " " + juce::String (juce::roundToInt (nx * 100.f)) + "   "
                                 + py.getName (8).toUpperCase() + " " + juce::String (juce::roundToInt (ny * 100.f));
        g.setFont (ui::value (10.5f * k));
        g.setColour (learning >= 0 ? t.accentText : (isMouseOver() ? t.text : t.textLo));
        g.drawText (txt, juce::Rectangle<float> (f.getX() + 8.f * k, f.getY() + 6.f * k, f.getWidth() - 16.f * k, 14.f * k), juce::Justification::topLeft, false);
    }

    //==============================================================================
    Fader::Fader (juce::RangedAudioParameter& p, juce::String lab, juce::String lw, juce::String rw, bool fromCentre)
        : param (p), label (std::move (lab)), leftWord (std::move (lw)), rightWord (std::move (rw)), centre (fromCentre)
    {
        setSliderStyle (juce::Slider::LinearHorizontal);
        setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        setVelocityBasedMode (false);
        setScrollWheelEnabled (true);
        setPopupMenuEnabled (false);
        attachment = std::make_unique<juce::SliderParameterAttachment> (p, *this, nullptr);
        setRepaintsOnMouseActivity (true);
    }

    Fader::~Fader() { attachment.reset(); }

    void Fader::setDot (float v)
    {
        if (std::abs (v - dot) > 0.002f) { dot = v; repaint(); }
    }

    void Fader::resetToDefault()
    {
        param.beginChangeGesture();
        param.setValueNotifyingHost (param.getDefaultValue());
        param.endChangeGesture();
    }

    void Fader::mouseDown (const juce::MouseEvent& e)
    {
        if (e.mods.isPopupMenu()) { if (onContextMenu) onContextMenu (*this); else resetToDefault(); return; }
        juce::Slider::mouseDown (e);
    }

    void Fader::mouseDoubleClick (const juce::MouseEvent&) { if (onTextEntryRequest) onTextEntryRequest (*this); }

    void Fader::paint (juce::Graphics& g)
    {
        const auto& t = tokensOf (*this);
        const float k = static_cast<float> (getHeight()) / 34.f;
        auto r = getLocalBounds().toFloat();
        const bool over = isMouseOverOrDragging();
        const float alpha = dimmed ? 0.45f : 1.f;

        // oben: NAME links, Wert rechts
        auto top = r.removeFromTop (15.f * k);
        drawCaps (g, learning ? juce::String ("LEARN") : label, top, 10.5f * k, (learning ? t.accentText : (over ? t.textHi : t.text)).withMultipliedAlpha (alpha),
                  juce::Justification::centredLeft, ui::SemiBold);
        g.setFont (ui::value (10.5f * k));
        g.setColour ((learning ? t.accentText : t.textLo).withMultipliedAlpha (alpha));
        g.drawText (learning ? juce::String ("move a MIDI knob") : param.getCurrentValueAsText(), top, juce::Justification::centredRight, false);

        // Spur
        auto track = r.removeFromTop (12.f * k);
        const float y = track.getCentreY();
        const float x0 = track.getX() + 5.f * k, x1 = track.getRight() - 5.f * k;
        const float pos = static_cast<float> (valueToProportionOfLength (getValue()));
        const float xp = x0 + (x1 - x0) * pos;
        g.setColour (t.hairline.withMultipliedAlpha (alpha));
        g.fillRoundedRectangle (juce::Rectangle<float> (x0, y - 1.5f * k, x1 - x0, 3.f * k), 1.5f * k);
        const float xs = centre ? x0 + (x1 - x0) * 0.5f : x0;
        g.setColour (t.accent.withMultipliedAlpha (alpha));
        g.fillRoundedRectangle (juce::Rectangle<float> (std::min (xs, xp), y - 1.5f * k, std::abs (xp - xs), 3.f * k), 1.5f * k);
        if (centre)
        {
            g.setColour (t.lineMid.withMultipliedAlpha (alpha));
            g.fillRect (juce::Rectangle<float> (1.f * k, 8.f * k).withCentre ({ xs, y }));
        }
        if (dot >= 0.f && std::abs (dot - pos) > 0.004f)
        {
            g.setColour (t.accentText.withMultipliedAlpha (alpha * 0.8f));
            g.fillEllipse (juce::Rectangle<float> (5.f * k, 5.f * k).withCentre ({ x0 + (x1 - x0) * dot, y - 5.5f * k }));
        }
        g.setColour (t.textHi.withMultipliedAlpha (alpha));
        g.fillEllipse (juce::Rectangle<float> ((over ? 12.f : 10.f) * k, (over ? 12.f : 10.f) * k).withCentre ({ xp, y }));

        // unten: Worte an den Enden
        auto words = r.removeFromTop (7.f * k);
        drawCaps (g, leftWord, words, 8.f * k, t.textLo.withMultipliedAlpha (alpha * 0.9f), juce::Justification::centredLeft, ui::Medium);
        drawCaps (g, rightWord, words, 8.f * k, t.textLo.withMultipliedAlpha (alpha * 0.9f), juce::Justification::centredRight, ui::Medium);
    }

    //==============================================================================
    EngineCard::EngineCard (int l, juce::RangedAudioParameter& ep) : layer (l), engineParam (ep)
    {
        setRepaintsOnMouseActivity (true);
    }

    juce::String EngineCard::shortName (int e)
    {
        static const char* names[] = { "BELL", "PLUCK", "PAD", "AIR", "KEYS", "FORMANT", "GRAIN", "TINE", "BODY" };
        return names[juce::jlimit (0, 8, e)];
    }

    juce::String EngineCard::description (int e)
    {
        static const char* text[] = {
            "Bells. BRIGHT adds shine, INHARM makes them metallic.",
            "Plucks. DAMP softens the string, PICK changes the body.",
            "Pads. SHAPE goes soft to buzzy, VOICES stacks it wider.",
            "Choirs. Breathy aah and ooh, BREATH adds air.",
            "Piano. TONE goes felt to bright, WARM detunes the strings.",
            "Formant. A synthetic vowel tone (no real voice). SIZE = throat size.",
            "Particles. Tiny grains, sparkles to clouds. SPREAD adds octaves.",
            "E-Piano. Struck tines - play hard and BARK makes it growl.",
            "Acoustic. Nylon, cello, reed or horn with a real body. LIFE = vibrato." };
        return text[juce::jlimit (0, 8, e)];
    }

    void EngineCard::setView (const EngineView& v)
    {
        const bool changed = v.engine != view.engine || v.on != view.on || v.source != view.source || std::abs (v.p1 - view.p1) > 0.002f
                             || std::abs (v.p2 - view.p2) > 0.002f || std::abs (v.p3 - view.p3) > 0.002f;
        view = v;
        if (changed) repaint();
    }

    void EngineCard::tick (float dt, float lv)
    {
        time += dt;
        level += (lv - level) * std::min (1.f, dt * 8.f);
        repaint (pictureArea().toNearestInt().expanded (2));
    }

    juce::Rectangle<float> EngineCard::selectorArea() const
    {
        return { static_cast<float> (getWidth()) - 188.f * k, 12.f * k, 172.f * k, 26.f * k };
    }

    juce::Rectangle<float> EngineCard::pictureArea() const
    {
        return { 16.f * k, 70.f * k, static_cast<float> (getWidth()) - 32.f * k, 52.f * k };
    }

    void EngineCard::step (int dir)
    {
        const int n = SourceLibrary::all().size();
        if (n == 0 || ! onPickSource) return;
        const int cur = currentSource ? currentSource (layer) : -1;
        int next = (cur + dir + n) % n;
        if (cur < 0)
        {
            // Layer ohne Bibliotheks-Klang (eigener Klang eines Presets): beim ersten Klang derselben Familie anfangen
            int first = 0;
            for (int i = 0; i < n; ++i)
                if (SourceLibrary::all().getReference (i).family == SourceLibrary::familyOf (view.engine)) { first = i; break; }
            next = dir > 0 ? first : (first - 1 + n) % n;
        }
        onPickSource (layer, next);
    }

    void EngineCard::showMenu()
    {
        const auto& lib = SourceLibrary::all();
        const int cur = currentSource ? currentSource (layer) : -1;
        juce::PopupMenu m;
        m.addSectionHeader (layer == 0 ? "SOUND A" : "SOUND B");
        for (const auto& fam : SourceLibrary::families())
        {
            juce::PopupMenu sub;
            bool any = false, holds = false;
            for (int i = 0; i < lib.size(); ++i)
                if (lib.getReference (i).family == fam)
                {
                    sub.addItem (i + 1, lib.getReference (i).name, true, i == cur);
                    any = true;
                    holds = holds || i == cur;
                }
            if (any) m.addSubMenu (fam.toUpperCase(), sub, true, nullptr, holds);
        }
        m.setLookAndFeel (&getLookAndFeel());
        juce::Component::SafePointer<EngineCard> sp (this);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withTargetScreenArea (localAreaToGlobal (selectorArea().toNearestInt())),
                         [sp] (int r)
                         {
                             if (auto* c = sp.getComponent(); c != nullptr && r > 0 && c->onPickSource)
                                 c->onPickSource (c->layer, r - 1);
                         });
    }

    void EngineCard::mouseDown (const juce::MouseEvent& e)
    {
        const auto s = selectorArea();
        if (! s.contains (e.position)) return;
        if (e.position.x < s.getX() + 26.f * k) step (-1);
        else if (e.position.x > s.getRight() - 26.f * k) step (1);
        else showMenu();
    }

    void EngineCard::paint (juce::Graphics& g)
    {
        const auto& t = tokensOf (*this);
        const auto all = getLocalBounds().toFloat();
        ui::drawGlass (g, all, ui::radiusPanel * k, t, k);

        // Kennbuchstabe
        auto badge = juce::Rectangle<float> (16.f * k, 13.f * k, 24.f * k, 24.f * k);
        g.setColour (view.on ? t.accentFill : t.fill);
        g.fillRoundedRectangle (badge, 6.f * k);
        g.setFont (ui::display (12.f * k));
        g.setColour (view.on ? t.accentText : t.textLo);
        g.drawText (layer == 0 ? "A" : "B", badge, juce::Justification::centred, false);

        // Engine-Wahl: < NAME >
        const auto s = selectorArea();
        const auto mouse = getMouseXYRelative().toFloat();
        const bool over = isMouseOver() && s.contains (mouse);
        ui::drawControlBox (g, s, false, over, false, true, t, k);
        ui::drawChevron (g, { s.getX() + 13.f * k, s.getCentreY() }, 6.f * k, 2, over && mouse.x < s.getX() + 26.f * k ? t.iconHi : t.icon, std::max (1.f, 1.3f * k));
        ui::drawChevron (g, { s.getRight() - 13.f * k, s.getCentreY() }, 6.f * k, 1, over && mouse.x > s.getRight() - 26.f * k ? t.iconHi : t.icon, std::max (1.f, 1.3f * k));
        g.setFont (ui::font (13.f * k, ui::SemiBold));
        g.setColour (t.textHi);
        g.drawFittedText (view.source.isNotEmpty() ? view.source : shortName (view.engine), s.reduced (26.f * k, 0.f).toNearestInt(),
                          juce::Justification::centred, 1, 0.75f);

        // ein Satz Erklärung
        g.setFont (ui::font (11.5f * k, ui::Regular));
        g.setColour (t.textLo);
        g.drawFittedText (description (view.engine), juce::Rectangle<float> (16.f * k, 44.f * k, all.getWidth() - 32.f * k, 22.f * k).toNearestInt(),
                          juce::Justification::centredLeft, 2, 0.9f);

        drawPicture (g, pictureArea());

        if (! view.on)
        {
            g.setColour (t.ground.withAlpha (0.55f));
            g.fillRoundedRectangle (all.withTrimmedTop (64.f * k).reduced (2.f * k), ui::radiusPanel * k);
        }
    }

    // Ein kleines Bild pro Engine, das zeigt, was die drei Regler tun
    void EngineCard::drawPicture (juce::Graphics& g, juce::Rectangle<float> area)
    {
        const auto& t = tokensOf (*this);
        g.setColour (t.well.withAlpha (0.55f));
        g.fillRoundedRectangle (area, 8.f * k);
        {
            juce::Graphics::ScopedSaveState ss (g);
            g.reduceClipRegion (area.toNearestInt());
            const auto in = area.reduced (10.f * k, 7.f * k);
            const float th = std::max (1.f, 1.5f * k);
            const juce::Colour line = t.accent.withAlpha (0.85f), soft = t.accent.withAlpha (0.35f);
            const float lv = 0.55f + 0.45f * std::min (1.f, level * 4.f);
            const float p1 = view.p1, p2 = view.p2, p3 = view.p3;
            juce::Path path;

            switch (view.engine)
            {
                case 0:     // BELL: Teiltöne als Linien. BRIGHT = mehr Linien, INHARM = verrutscht, DECAY = Länge
                {
                    const int n = 3 + juce::roundToInt (p1 * 12.f);
                    for (int i = 1; i <= n; ++i)
                    {
                        const float fi = static_cast<float> (i);
                        const float ratio = fi * (1.f + p3 * 0.09f * std::pow (fi, 1.25f));
                        const float x = in.getX() + in.getWidth() * std::log2 (ratio + 0.5f) / std::log2 (24.f);
                        if (x > in.getRight()) break;
                        const float h = in.getHeight() * std::exp (-(fi - 1.f) * (1.15f - p1) * 0.45f) * lv;
                        const float fade = 0.25f + 0.75f * p2;
                        g.setColour (t.accent.withAlpha (0.25f + 0.65f * fade * std::exp (-fi * 0.06f)));
                        g.fillRect (juce::Rectangle<float> (x, in.getBottom() - h, th * 1.4f, h));
                    }
                    break;
                }
                case 1:     // PLUCK: gezupfte Saite (Spitze an der Anschlagstelle), klingt aus
                {
                    const float pick = 0.08f + 0.42f * p2;
                    for (int ghost = 3; ghost >= 0; --ghost)
                    {
                        const float amp = in.getHeight() * 0.45f * std::pow (0.55f + 0.35f * p3, static_cast<float> (ghost)) * lv;
                        const float wob = std::sin (time * 5.f + static_cast<float> (ghost)) ;
                        path.clear();
                        for (int i = 0; i <= 64; ++i)
                        {
                            const float u = static_cast<float> (i) / 64.f;
                            float yv = u < pick ? u / pick : (1.f - u) / (1.f - pick);
                            // gedämpfte Saite: Ecke wird rund
                            yv = yv * (1.f - p1 * 0.6f) + p1 * 0.6f * std::sin (u * dsp_pi());
                            const float y = in.getCentreY() - yv * amp * wob;
                            if (i == 0) path.startNewSubPath (in.getX() + u * in.getWidth(), y); else path.lineTo (in.getX() + u * in.getWidth(), y);
                        }
                        g.setColour (ghost == 0 ? line : soft.withMultipliedAlpha (1.f - 0.2f * static_cast<float> (ghost)));
                        g.strokePath (path, juce::PathStrokeType (ghost == 0 ? th : th * 0.7f));
                    }
                    break;
                }
                case 2:     // PAD: Wellenform (Sinus -> Säge -> Puls), Unisono = Geister daneben
                {
                    const int voices = 1 + juce::roundToInt (p2 * 6.f);
                    for (int v = voices - 1; v >= 0; --v)
                    {
                        const float off = voices == 1 ? 0.f : (static_cast<float> (v) / static_cast<float> (voices - 1) - 0.5f) * 0.18f * p2;
                        path.clear();
                        for (int i = 0; i <= 96; ++i)
                        {
                            const float u = static_cast<float> (i) / 96.f;
                            const float ph = frac (u * 2.f + off + time * 0.05f * static_cast<float> (v));
                            const float sine = std::sin (ph * 2.f * dsp_pi());
                            const float saw = 1.f - 2.f * ph;
                            const float pul = ph < 0.5f ? 0.8f : -0.8f;
                            const float m = p1;
                            const float yv = m < 0.5f ? sine * (1.f - 2.f * m) + saw * 2.f * m : saw * (2.f - 2.f * m) + pul * (2.f * m - 1.f);
                            const float y = in.getCentreY() - yv * in.getHeight() * 0.42f * lv;
                            if (i == 0) path.startNewSubPath (in.getX() + u * in.getWidth(), y); else path.lineTo (in.getX() + u * in.getWidth(), y);
                        }
                        g.setColour (v == 0 ? line : soft.withMultipliedAlpha (0.8f));
                        g.strokePath (path, juce::PathStrokeType (v == 0 ? th : th * 0.7f));
                    }
                    break;
                }
                case 3:     // AIR: Klangfarbe der Stimme (drei Formant-Hügel), Atem = Rauschen, Vibrato = Wellen
                {
                    float fr[3];
                    AirEngine::formants (p1, fr);
                    auto xOf = [&in] (float hz) { return in.getX() + in.getWidth() * std::log2 (hz / 150.f) / std::log2 (5000.f / 150.f); };
                    path.clear();
                    for (int i = 0; i <= 96; ++i)
                    {
                        const float u = static_cast<float> (i) / 96.f;
                        const float hz = 150.f * std::pow (5000.f / 150.f, u);
                        float yv = 0.f;
                        const float gains[3] = { 1.f, 0.6f, 0.25f };
                        for (int f = 0; f < 3; ++f) { const float d = std::log2 (hz / fr[f]) * 3.2f; yv += gains[f] * std::exp (-d * d); }
                        yv = std::min (1.f, yv) * (1.f + 0.06f * p3 * std::sin (time * 6.f + u * 9.f));
                        const float y = in.getBottom() - yv * in.getHeight() * 0.9f * lv;
                        if (i == 0) path.startNewSubPath (in.getX(), y); else path.lineTo (in.getX() + u * in.getWidth(), y);
                    }
                    g.setColour (line);
                    g.strokePath (path, juce::PathStrokeType (th));
                    juce::Random rnd (static_cast<juce::int64> (time * 12.f));
                    g.setColour (soft);
                    for (int i = 0; i < juce::roundToInt (p2 * 70.f); ++i)
                        g.fillRect (juce::Rectangle<float> (in.getX() + rnd.nextFloat() * in.getWidth(), in.getY() + rnd.nextFloat() * in.getHeight(), th, th));
                    juce::ignoreUnused (xOf);
                    break;
                }
                case 4:     // KEYS: Hammer-Spektrum als Balken, klingt je nach DECAY aus, WARM = doppelte Linien
                {
                    const int n = 16;
                    const float nc = 1.6f + 16.f * p1 * 0.8f;
                    for (int i = 1; i <= n; ++i)
                    {
                        const float fi = static_cast<float> (i);
                        float a = 1.f / (1.f + (fi / nc) * (fi / nc)) / std::pow (fi, 0.6f);
                        a *= 0.15f + 0.85f * std::abs (std::sin (dsp_pi() * fi / 8.3f));
                        const float x = in.getX() + in.getWidth() * (fi - 0.5f) / static_cast<float> (n);
                        const float h = in.getHeight() * std::min (1.f, a * 1.25f) * lv;
                        g.setColour (t.accent.withAlpha (0.35f + 0.5f * p2));
                        g.fillRect (juce::Rectangle<float> (x, in.getBottom() - h, in.getWidth() / static_cast<float> (n) * 0.38f, h));
                        if (p3 > 0.05f)
                        {
                            g.setColour (soft.withMultipliedAlpha (p3));
                            g.fillRect (juce::Rectangle<float> (x + in.getWidth() / static_cast<float> (n) * 0.42f, in.getBottom() - h * 0.55f,
                                                                in.getWidth() / static_cast<float> (n) * 0.16f, h * 0.55f));
                        }
                    }
                    break;
                }
                case 5:     // VOX: Mundraum (fünf Formanten) und der gesungene Vokal
                {
                    float fr[5], ga[5], bw[5];
                    VoxEngine::formants (p1, fr, ga, bw);
                    const float shift = std::exp2 ((p2 - 0.5f) * 1.1f);
                    path.clear();
                    for (int i = 0; i <= 120; ++i)
                    {
                        const float u = static_cast<float> (i) / 120.f;
                        const float hz = 150.f * std::pow (6000.f / 150.f, u);
                        float yv = 0.f;
                        for (int f = 0; f < 5; ++f)
                        {
                            const float d = (hz - fr[f] * shift) / (bw[f] * 2.2f + 60.f);
                            yv += std::sqrt (ga[f]) * 1.f / (1.f + d * d);
                        }
                        yv = std::min (1.f, yv * 0.9f);
                        const float y = in.getBottom() - yv * in.getHeight() * 0.9f * lv;
                        if (i == 0) path.startNewSubPath (in.getX() + 34.f * k, y); else path.lineTo (in.getX() + 34.f * k + u * (in.getWidth() - 34.f * k), y);
                    }
                    g.setColour (line);
                    g.strokePath (path, juce::PathStrokeType (th));
                    static const char* vow[] = { "AH", "EH", "EE", "OH", "OO" };
                    g.setFont (ui::display (13.f * k));
                    g.setColour (t.textHi);
                    g.drawText (vow[juce::jlimit (0, 4, juce::roundToInt (p1 * 4.f))], juce::Rectangle<float> (in.getX(), in.getY(), 34.f * k, in.getHeight()), juce::Justification::centredLeft, false);
                    if (p3 > 0.05f)
                    {
                        g.setColour (soft);
                        g.drawArrow ({ in.getX() + 6.f * k, in.getBottom() - 2.f * k, in.getX() + 6.f * k + 22.f * k * p3, in.getBottom() - 2.f * k }, th * 0.8f, 5.f * k, 5.f * k);
                    }
                    break;
                }
                case 6:     // GRAIN: Körner als kurze Striche, Höhe = Tonhöhe (SPREAD), Länge = SIZE, Menge = DENSITY
                {
                    const int count = 6 + juce::roundToInt (p1 * 60.f);
                    const float len = (4.f + 60.f * p2) * k;
                    for (int i = 0; i < count; ++i)
                    {
                        const float seed = static_cast<float> (i) * 0.6180339f;
                        const float u = frac (seed * 7.13f + time * (0.05f + 0.02f * frac (seed * 3.7f)));
                        const float r1 = frac (seed * 11.3f), r2 = frac (seed * 5.9f);
                        const float ratio = GrainEngine::pitchRatio (p3, r1, r2);
                        const float yv = std::log2 (ratio) / 3.f;          // -1..2 Oktaven
                        const float y = in.getCentreY() + in.getHeight() * 0.18f - yv * in.getHeight() * 0.32f;
                        const float x = in.getX() + u * (in.getWidth() + len) - len;
                        const float fade = std::sin (u * dsp_pi());
                        g.setColour (t.accent.withAlpha (0.25f + 0.6f * fade * lv));
                        g.fillRoundedRectangle (juce::Rectangle<float> (x, y - th, len, th * 2.f), th);
                    }
                    break;
                }
                case 7:     // TINE: Spannung am Tonabnehmer über zwei Schwingungen (BARK verbiegt sie), Ping = TONE, Ausklang = DECAY
                {
                    const float drive = TineEngine::driveFor (0.85f, p2, 220.f), off = TineEngine::offsetFor (p2);
                    const int steps = 120;
                    const float decayT = 0.25f + 0.75f * std::min (1.f, p3 / 12.f);
                    juce::Path wave;
                    float prev = TineEngine::pickup (0.f, off), peak = 1.0e-6f;
                    std::array<float, 121> ys {};
                    for (int i = 0; i <= steps; ++i)
                    {
                        const float u = static_cast<float> (i) / static_cast<float> (steps);
                        const float x = drive * std::sin (u * 2.5f * 2.f * dsp_pi()) * std::exp (-u * (1.2f - decayT));
                        const float pv = TineEngine::pickup (x, off);
                        ys[static_cast<size_t> (i)] = pv - prev; prev = pv;
                        peak = std::max (peak, std::abs (ys[static_cast<size_t> (i)]));
                    }
                    for (int i = 0; i <= steps; ++i)
                    {
                        const float u = static_cast<float> (i) / static_cast<float> (steps);
                        const float ping = p1 * 0.25f * std::exp (-u * 18.f) * std::sin (u * 2.5f * 2.f * dsp_pi() * 6.27f);
                        const float y = in.getCentreY() - (ys[static_cast<size_t> (i)] / peak * 0.8f + ping) * in.getHeight() * 0.42f;
                        const float x = in.getX() + u * in.getWidth();
                        if (i == 0) wave.startNewSubPath (x, y); else wave.lineTo (x, y);
                    }
                    g.setColour (t.accent.withAlpha (0.45f + 0.5f * lv));
                    g.strokePath (wave, juce::PathStrokeType (th * 1.3f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
                    break;
                }
                case 8:     // BODY: Resonanzen des Korpus (Kurve) und die Teiltöne eines Tons darunter (TONE), LIFE lässt sie zittern
                {
                    const int kind = juce::roundToInt (p1 * 3.f);
                    const float lo = std::log2 (70.f), hi = std::log2 (5200.f), base = in.getBottom();
                    auto xOf = [&] (float hz) { return in.getX() + (std::log2 (hz) - lo) / (hi - lo) * in.getWidth(); };
                    juce::Path curve;
                    for (int i = 0; i <= 140; ++i)
                    {
                        const float u = static_cast<float> (i) / 140.f;
                        const float gn = BodyEngine::bodyGain (kind, 0, std::exp2 (lo + (hi - lo) * u));
                        const float y = base - std::min (1.f, 0.42f * std::sqrt (gn)) * in.getHeight();
                        if (i == 0) curve.startNewSubPath (in.getX(), y); else curve.lineTo (in.getX() + u * in.getWidth(), y);
                    }
                    g.setColour (t.accent.withAlpha (0.35f + 0.25f * lv));
                    g.strokePath (curve, juce::PathStrokeType (th, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
                    const float f0 = 110.f, cut = 600.f * std::pow (7.f, p2);
                    for (int h = 1; h <= 40; ++h)
                    {
                        const float shake = 1.f + 0.25f * p3 * std::sin (time * (3.f + frac (static_cast<float> (h) * 0.618f) * 3.f) + static_cast<float> (h));
                        const float a = BodyEngine::bodyGain (kind, 0, f0 * static_cast<float> (h)) / (1.f + std::pow (f0 * static_cast<float> (h) / cut, 2.f)) * shake;
                        const float hgt = std::min (1.f, 0.36f * std::sqrt (std::max (0.f, a))) * in.getHeight();
                        g.setColour (t.accent.withAlpha (0.45f + 0.5f * lv));
                        g.fillRect (juce::Rectangle<float> (xOf (f0 * static_cast<float> (h)) - th * 0.5f, base - hgt, th, hgt));
                    }
                    break;
                }
                default: break;
            }
        }
    }
}
