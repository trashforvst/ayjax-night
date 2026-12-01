#include "UiTokens.h"
#include "NightFonts.h"

#include <array>
#include <cmath>

namespace ui
{
    //==============================================================================
    // Kontrast nach WCAG 2
    static float channel (float c) { return c <= 0.03928f ? c / 12.92f : std::pow ((c + 0.055f) / 1.055f, 2.4f); }

    static float luminance (juce::Colour c)
    {
        return 0.2126f * channel (c.getFloatRed()) + 0.7152f * channel (c.getFloatGreen()) + 0.0722f * channel (c.getFloatBlue());
    }

    float contrast (juce::Colour fg, juce::Colour bg)
    {
        const float a = luminance (fg), b = luminance (bg);
        return (std::max (a, b) + 0.05f) / (std::min (a, b) + 0.05f);
    }

    // Schiebt eine (deckende) Farbe so lange von ihrem Grund weg (zu Weiß auf dunklem, zu Schwarz auf hellem Grund),
    // bis das Verhältnis erreicht ist. Der Farbton bleibt dabei so weit wie möglich erhalten.
    static juce::Colour ensure (juce::Colour fg, juce::Colour bg, float ratio)
    {
        const auto target = luminance (bg) < 0.4f ? juce::Colours::white : juce::Colours::black;

        for (int i = 0; i <= 20 && contrast (fg, bg) < ratio; ++i)
            fg = fg.interpolatedWith (target, 0.08f);

        return fg;
    }

    static Tokens build (const Palette& th)
    {
        Tokens t;
        t.light   = th.light;
        t.ground  = th.bg;
        t.surface = th.bg.overlaidWith (th.smoke.withAlpha (th.light ? 0.03f : 0.05f));
        t.raised  = th.bg.overlaidWith (th.smoke.withAlpha (th.light ? 0.04f : 0.08f));        // deckende Entsprechung des Glases
        t.well    = th.light ? th.bg.darker (0.05f) : th.bg.darker (0.35f);
        t.scrim   = juce::Colours::black.withAlpha (0.78f);
        t.onImage = juce::Colours::white.withAlpha (0.95f);

        // Glas: neutrale Aufhellung (dunkle Themes) bzw. Abdunklung (helle Themes), keine Rahmen
        const auto lift = th.light ? juce::Colours::black : juce::Colours::white;
        t.fill      = lift.withAlpha (th.light ? 0.055f : 0.07f);
        t.fillHover = lift.withAlpha (th.light ? 0.10f  : 0.13f);
        t.fillDown  = lift.withAlpha (th.light ? 0.16f  : 0.20f);

        t.gridFaint = th.smoke.withAlpha (th.light ? 0.09f : 0.06f);
        t.hairline  = th.smoke.withAlpha (th.light ? 0.16f : 0.10f);
        t.outline   = th.smoke.withAlpha (th.light ? 0.34f : 0.26f);
        t.lineMid   = th.smoke.withAlpha (0.55f);
        t.lineHi    = th.smoke.withAlpha (0.90f);

        const auto tint = th.bg.interpolatedWith (th.smoke, th.light ? 0.02f : 0.07f);
        t.glass       = tint.withAlpha (th.light ? 0.80f : 0.70f);
        t.glassPop    = tint.withAlpha (th.light ? 0.90f : 0.86f);
        t.glassRim    = juce::Colours::white.withAlpha (th.light ? 0.70f : 0.17f);
        t.sheen       = juce::Colours::white.withAlpha (th.light ? 0.30f : 0.075f);
        t.headerScrim = (th.light ? th.bg : th.bg.darker (0.6f)).withAlpha (th.light ? 0.72f : 0.62f);

        // Text: aus smoke bzw. der ersten Akzentfarbe, immer gegen die hellste/dunkelste UI-Fläche geprüft
        const auto worst = t.raised.overlaidWith (t.fillHover);          // ungünstigster Grund: Glas mit Feld unter der Maus
        const auto strong = th.light ? th.a.interpolatedWith (juce::Colours::black, 0.25f) : juce::Colours::white.interpolatedWith (th.smoke, 0.06f);
        t.textHi  = ensure (strong, worst, 10.f);
        t.text    = ensure (worst.overlaidWith (th.smoke.withAlpha (0.96f)), worst, 6.2f);
        t.textLo  = ensure (worst.overlaidWith (th.smoke.withAlpha (0.80f)), worst, minTextContrast + 0.2f);
        t.textOff = worst.overlaidWith (th.smoke.withAlpha (0.45f));

        t.iconLo = ensure (worst.overlaidWith (th.smoke.withAlpha (0.62f)), worst, 3.2f);
        t.icon   = t.textLo;
        t.iconHi = t.text;

        t.accent     = ensure (th.a, worst, 3.f);
        t.accentText = ensure (th.a, worst, minTextContrast + 0.2f);
        t.accentWash = t.accent.withAlpha (th.light ? 0.10f : 0.08f);
        t.accentFill = t.accent.withAlpha (th.light ? 0.20f : 0.17f);
        t.accentLine = t.accent.withAlpha (0.80f);
        t.onAccent   = contrast (juce::Colours::black, t.accent) >= contrast (juce::Colours::white, t.accent) ? juce::Colours::black
                                                                                                             : juce::Colours::white;

        t.signal = ensure (juce::Colour (th.light ? 0xffc8281eu : 0xffff4a3cu), worst, 3.f);       // Aufnahme: die einzige feste Farbe
        t.focus  = t.accentText;
        return t;
    }

    const Tokens& tokens (const Palette& th)
    {
        // kleiner Zwischenspeicher: die Oberfläche fragt pro Bild oft nach denselben Farben
        struct Slot { juce::uint32 key[4] { 0, 0, 0, 0 }; bool light = false, valid = false; Tokens t; };
        static std::array<Slot, 16> cache;
        static size_t next = 0;
        const juce::uint32 key[4] = { th.bg.getARGB(), th.smoke.getARGB(), th.a.getARGB(), th.b.getARGB() };

        for (auto& s : cache)
            if (s.valid && s.light == th.light && s.key[0] == key[0] && s.key[1] == key[1] && s.key[2] == key[2] && s.key[3] == key[3])
                return s.t;

        auto& s = cache[next];
        next = (next + 1) % cache.size();
        s.t = build (th);
        for (int i = 0; i < 4; ++i) s.key[i] = key[i];
        s.light = th.light;
        s.valid = true;
        return s.t;
    }

    //==============================================================================
    // Schriften: einmal aus den eingebetteten Dateien laden
    static juce::Typeface::Ptr face (int which)
    {
        static const juce::Typeface::Ptr faces[4] = {
            juce::Typeface::createSystemTypefaceFor (NightFonts::IBMPlexSansRegular_ttf,  static_cast<size_t> (NightFonts::IBMPlexSansRegular_ttfSize)),
            juce::Typeface::createSystemTypefaceFor (NightFonts::IBMPlexSansMedium_ttf,   static_cast<size_t> (NightFonts::IBMPlexSansMedium_ttfSize)),
            juce::Typeface::createSystemTypefaceFor (NightFonts::IBMPlexSansSemiBold_ttf, static_cast<size_t> (NightFonts::IBMPlexSansSemiBold_ttfSize)),
            juce::Typeface::createSystemTypefaceFor (NightFonts::MichromaRegular_ttf,     static_cast<size_t> (NightFonts::MichromaRegular_ttfSize)) };

        return faces[juce::jlimit (0, 3, which)];
    }

    static juce::Font make (int which, float size, float tracking)
    {
        if (auto tf = face (which))
            return juce::Font (juce::FontOptions (tf).withHeight (std::max (1.f, size)).withKerningFactor (tracking));   // direkt mit Schrift (sonst JUCE-9-Assertion wegen Standard-Stil)

        return juce::Font (juce::FontOptions (std::max (1.f, size)));            // sollte nie passieren (Datei ist eingebettet)
    }

    juce::Font font (float size, Weight w, float tracking)   { return make (static_cast<int> (w), size * 1.06f, tracking); }
    juce::Font display (float size, float tracking)          { return make (3, size * 0.94f, tracking); }

    float textWidth (const juce::Font& f, const juce::String& s) { return juce::GlyphArrangement::getStringWidth (f, s); }

    //==============================================================================
    static bool focusShown = false;
    bool focusVisible()            { return focusShown; }
    void setFocusVisible (bool v)  { focusShown = v; }

    //==============================================================================
    float px (float k) { return std::max (1.f, std::round (hair * k)); }

    void drawGlass (juce::Graphics& g, const juce::Path& shape, juce::Rectangle<float> b, const Tokens& t, float k, bool pop)
    {
        g.setColour (pop ? t.glassPop : t.glass);
        g.fillPath (shape);

        // Schimmer: oben heller, läuft nach unten aus
        g.setGradientFill (juce::ColourGradient (t.sheen, b.getX(), b.getY(), t.sheen.withAlpha (0.f), b.getX(),
                                                 b.getY() + std::min (b.getHeight(), 120.f * k), false));
        g.fillPath (shape);

        // Lichtkante: oben sichtbar, unten kaum
        g.setGradientFill (juce::ColourGradient (t.glassRim, b.getX(), b.getY(), t.glassRim.withMultipliedAlpha (0.25f), b.getX(), b.getBottom(), false));
        g.strokePath (shape, juce::PathStrokeType (px (k)));
    }

    void drawGlass (juce::Graphics& g, juce::Rectangle<float> b, float rad, const Tokens& t, float k, bool pop)
    {
        juce::Path p;
        p.addRoundedRectangle (b.reduced (px (k) * 0.5f), rad);
        drawGlass (g, p, b, t, k, pop);
    }

    void drawPanelGround (juce::Graphics&, juce::Rectangle<float>, const Tokens&, float)
    {
        // nichts: das Glas zeichnet das Fenster selbst (AyLookAndFeel::drawCallOutBoxBackground), der Inhalt liegt direkt darauf
    }

    void drawSeparator (juce::Graphics& g, float x0, float x1, float y, const Tokens& t, float k)
    {
        g.setColour (t.hairline);
        g.fillRect (x0, std::floor (y), x1 - x0, px (k));
    }

    void drawVSeparator (juce::Graphics& g, float x, float y0, float y1, const Tokens& t, float k)
    {
        g.setColour (t.hairline);
        g.fillRect (std::floor (x), y0, px (k), y1 - y0);
    }

    void drawMicroLabel (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& text, const Tokens& t, float k, juce::Justification j)
    {
        g.setFont (caps (tMicro * k));
        g.setColour (t.textLo);
        g.drawText (text.toUpperCase(), r, j, false);
    }

    void drawPanelHeader (juce::Graphics& g, juce::Rectangle<float> area, const juce::String& title, const juce::String& right,
                          const Tokens& t, float k)
    {
        g.setFont (display (tSmall * k));
        g.setColour (t.textHi);
        g.drawText (title.toUpperCase(), area, juce::Justification::centredLeft, false);

        if (right.isNotEmpty())
            drawMicroLabel (g, area, right, t, k, juce::Justification::centredRight);
    }

    void drawControlBox (juce::Graphics& g, juce::Rectangle<float> r, bool active, bool over, bool down, bool enabled,
                         const Tokens& t, float k)
    {
        // Glas-Pille: nur eine durchscheinende Füllung, kein Rahmen. Aktiv = Akzent-Tönung mit feiner Akzentkante
        // (so ist der Zustand auch ohne Farbe zu erkennen).
        const float rad = std::min (radius * k, r.getHeight() * 0.5f);

        g.setColour (active ? (down ? t.accentFill.withMultipliedAlpha (1.5f) : (over ? t.accentFill.withMultipliedAlpha (1.25f) : t.accentFill))
                            : (down ? t.fillDown : (over ? t.fillHover : t.fill)));
        g.fillRoundedRectangle (r, rad);

        if (active && enabled)
        {
            g.setColour (t.accentLine.withMultipliedAlpha (0.5f));
            g.drawRoundedRectangle (r.reduced (px (k) * 0.5f), rad, px (k));
        }
    }

    void drawChip (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& text, bool active, bool over, bool down,
                   bool enabled, const Tokens& t, float k)
    {
        drawControlBox (g, r, active, over, down, enabled, t, k);
        g.setFont (font (tSmall * k, active ? SemiBold : Medium));
        g.setColour (! enabled ? t.textOff : (active ? t.textHi : (over ? t.text : t.textLo)));
        g.drawText (text, r.reduced (sp1 * k, 0.f), juce::Justification::centred, true);
    }

    void drawTextButton (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& text, bool primary, bool over, bool down,
                         bool enabled, const Tokens& t, float k)
    {
        if (primary && enabled)                  // Hauptaktion: Akzent-Umriss, der sich unter der Maus ganz füllt
        {
            const float rad = std::min (radius * k, r.getHeight() * 0.5f), line = px (k);
            const auto box = r.reduced (line * 0.5f);
            const bool solid = over || down;
            g.setColour (solid ? (down ? t.accent.withMultipliedAlpha (0.85f) : t.accent) : t.accentFill);
            g.fillRoundedRectangle (box, rad);
            g.setColour (t.accent);
            g.drawRoundedRectangle (box, rad, line);
            g.setFont (font (tSmall * k, SemiBold, trackLabel));
            g.setColour (solid ? t.onAccent : t.textHi);
            g.drawText (text, r.reduced (sp1 * k, 0.f), juce::Justification::centred, true);
            return;
        }

        drawControlBox (g, r, false, over, down, enabled, t, k);
        g.setFont (font (tSmall * k, Medium, trackLabel));
        g.setColour (! enabled ? t.textOff : (over ? t.textHi : t.text));
        g.drawText (text, r.reduced (sp1 * k, 0.f), juce::Justification::centred, true);
    }

    void drawToggle (juce::Graphics& g, juce::Rectangle<float> r, bool on, bool over, const Tokens& t, float k)
    {
        const float rad = 4.f * k;
        g.setColour (on ? t.accentFill.withMultipliedAlpha (1.4f) : (over ? t.fillDown : t.fillHover));
        g.fillRoundedRectangle (r, rad);

        if (on)
        {
            g.setColour (t.accent);
            g.fillRoundedRectangle (r.reduced (std::max (2.f, r.getWidth() * 0.27f)), rad * 0.4f);
        }
    }

    void drawFocusMark (juce::Graphics& g, juce::Rectangle<float> r, const Tokens& t, float k)
    {
        const float w = std::max (1.5f, strokeBold * k);
        g.setColour (t.focus);
        g.drawRoundedRectangle (r.reduced (w * 0.5f), std::min (radius * k, r.getHeight() * 0.5f), w);
    }

    void drawCornerMarks (juce::Graphics& g, juce::Rectangle<float> r, float len, float th, juce::Colour c)
    {
        g.setColour (c);
        const float x0 = r.getX(), y0 = r.getY(), x1 = r.getRight(), y1 = r.getBottom();
        len = std::min (len, std::min (r.getWidth(), r.getHeight()) * 0.5f);

        g.fillRect (x0, y0, len, th);            g.fillRect (x0, y0, th, len);
        g.fillRect (x1 - len, y0, len, th);      g.fillRect (x1 - th, y0, th, len);
        g.fillRect (x0, y1 - th, len, th);       g.fillRect (x0, y1 - len, th, len);
        g.fillRect (x1 - len, y1 - th, len, th); g.fillRect (x1 - th, y1 - len, th, len);
    }

    void drawChevron (juce::Graphics& g, juce::Point<float> c, float size, int direction, juce::Colour col, float thickness)
    {
        const float a = size * 0.5f, b = size * 0.27f;
        juce::Point<float> p0, p1, p2;

        switch (direction)
        {
            case 1:  p0 = { c.x - b, c.y - a }; p1 = { c.x + b, c.y };     p2 = { c.x - b, c.y + a }; break;   // rechts
            case 2:  p0 = { c.x + b, c.y - a }; p1 = { c.x - b, c.y };     p2 = { c.x + b, c.y + a }; break;   // links
            case 3:  p0 = { c.x - a, c.y + b }; p1 = { c.x, c.y - b };     p2 = { c.x + a, c.y + b }; break;   // oben
            default: p0 = { c.x - a, c.y - b }; p1 = { c.x, c.y + b };     p2 = { c.x + a, c.y - b }; break;   // unten
        }

        g.setColour (col);
        g.drawLine (p0.x, p0.y, p1.x, p1.y, thickness);
        g.drawLine (p1.x, p1.y, p2.x, p2.y, thickness);
    }

    void styleField (juce::TextEditor& e, const Tokens& t, float k, const juce::String& hint)
    {
        e.setColour (juce::TextEditor::backgroundColourId,      t.fill);
        e.setColour (juce::TextEditor::textColourId,            t.textHi);
        e.setColour (juce::TextEditor::outlineColourId,         juce::Colours::transparentBlack);
        e.setColour (juce::TextEditor::focusedOutlineColourId,  t.accentLine);
        e.setColour (juce::TextEditor::shadowColourId,          juce::Colours::transparentBlack);
        e.setColour (juce::TextEditor::highlightColourId,       t.accentFill.withMultipliedAlpha (1.6f));
        e.setColour (juce::TextEditor::highlightedTextColourId, t.textHi);
        e.setColour (juce::CaretComponent::caretColourId,       t.accent);
        e.setFont (font (tBody * k));
        e.applyFontToAllText (font (tBody * k));
        if (hint.isNotEmpty())
            e.setTextToShowWhenEmpty (hint, t.textLo);
        e.repaint();
    }
}
