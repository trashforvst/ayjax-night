#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

// GEMEINSAME HILFSDATEI der AYJAX-Plugins (übernommen aus AYJAX Visuals, Source/UiTokens.*).
// Für Places und NIGHT erweitert: die Farben kommen nicht aus einer Theme-Tabelle, sondern aus der Farbwelt des Ortes (Palette).
// Wird in beiden Plugins gleich gehalten; später als gemeinsames Modul auslagerbar.
//
// Das Design-System der Oberfläche an EINER Stelle: Farben (aus dem aktiven Theme berechnet), Abstände, Schriftgrößen,
// Strichstärken, Radien, Dauern und die gemeinsamen Bausteine (Feld-Kopf, Chip, Schalter, Textfeld, Trennlinie).
// Kein Bildschirm schreibt eine Farbe oder Größe direkt hin - wer hier einen Wert ändert, ändert das ganze Plugin.
//
// Schriften (beide SIL Open Font License 1.1, als BinaryData im Plugin eingebettet, siehe Assets/fonts):
//   Michroma        - breite, eckige, technische Schrift: Wortmarke und Abschnitts-Titel
//   IBM Plex Sans   - gut lesbare kleine Schrift für Beschriftungen und Werte (Ziffern sind gleich breit: Zahlen springen nicht)
namespace ui
{
    //==============================================================================
    // Abstände (ruhiges Raster mit wenigen Werten), alle in u (Einheit der Oberfläche)
    constexpr float sp1 = 4.f, sp2 = 8.f, sp3 = 12.f, sp4 = 16.f, sp6 = 24.f;

    // Schriftgrößen in u. Nichts ist kleiner als 10.
    constexpr float tMicro = 10.f;      // Mikro-Beschriftung (gesperrt gesetzt)
    constexpr float tSmall = 11.f;      // Werte, Listen
    constexpr float tBody  = 12.f;      // Tasten, Felder
    constexpr float tTitle = 13.f;      // Titel eines Feldes
    constexpr float tHead  = 15.f;      // große Zahl / Überschrift

    // Laufweite (Anteil der Schrifthöhe)
    constexpr float trackNone = 0.f, trackLabel = 0.07f, trackCaps = 0.13f, trackDisplay = 0.16f;

    // Strichstärken in u (hair wird immer auf ganze Gerätepixel gesetzt)
    constexpr float hair = 1.f, stroke = 1.25f, strokeBold = 1.75f;

    // Radien in u: weich gerundetes Glas
    constexpr float radius = 7.f, radiusPanel = 14.f;

    // Höhen gleicher Bedienelemente in u
    constexpr float hControl = 24.f, hRow = 28.f, hBar = 36.f;

    // Dauern in Millisekunden (kein Nachfedern)
    constexpr int durFast = 100, durBase = 140;

    // Text muss mindestens diesen Kontrast zu seinem Grund haben
    constexpr float minTextContrast = 4.5f;

    //==============================================================================
    // Alle Farben der Oberfläche, zur Laufzeit aus bg / smoke / a / light des Themes berechnet (b wird nie für Text benutzt).
    struct Tokens
    {
        bool light = false;

        // Flächen: fast gleiche Töne, nur kleine Stufen
        juce::Colour ground;        // Hintergrund des Fensters (= Theme-Hintergrund)
        juce::Colour surface;       // Kopfleiste und Bedienfeld
        juce::Colour raised;        // schwebende Fenster (Menüs, Editoren)
        juce::Colour well;          // vertiefte Fläche (Graph, Vorschau)
        juce::Colour scrim;         // Abdunklung für Text auf Bildern
        juce::Colour onImage;       // Text und Rahmen direkt auf einem Vorschaubild

        // Glas: durchscheinende Flächen, die über den Visuals schweben
        juce::Colour glass;         // Bedienfeld (die Visuals scheinen deutlich durch)
        juce::Colour glassPop;      // kleine Fenster (dichter, damit Text lesbar bleibt)
        juce::Colour glassRim;      // feiner heller Rand oben (Lichtkante)
        juce::Colour sheen;         // heller Schimmer, läuft nach unten aus
        juce::Colour headerScrim;   // weiche Abdunklung hinter den schwebenden Symbolen der Kopfzeile

        // Füllungen von Bedienelementen
        juce::Colour fill, fillHover, fillDown;

        // Linien
        juce::Colour gridFaint;     // Raster in Graphen
        juce::Colour hairline;      // Trennlinien, Ränder
        juce::Colour outline;       // Rand eines Bedienelements unter der Maus
        juce::Colour lineMid, lineHi;

        // Text (alle mindestens 4.5:1 gegen raised/surface)
        juce::Colour textHi;        // Werte, Titel, aktiver Eintrag
        juce::Colour text;          // normale Einträge
        juce::Colour textLo;        // Beschriftungen, Hinweise
        juce::Colour textOff;       // ausgeschaltet (nicht bedienbar)

        // Symbole
        juce::Colour iconLo, icon, iconHi;

        // Akzent = "aktiv"
        juce::Colour accent;        // Linien, Marken, Wertbogen
        juce::Colour accentText;    // Akzent als Text (Kontrast geprüft)
        juce::Colour accentWash;    // sehr leichte Tönung
        juce::Colour accentFill;    // Füllung eines aktiven Elements
        juce::Colour accentLine;    // Rand eines aktiven Elements
        juce::Colour onAccent;      // Text auf voller Akzentfläche

        // die eine Signalfarbe: Aufnahme
        juce::Colour signal;

        juce::Colour focus;         // Tastatur-Fokus
    };

    // Farbwelt: Hintergrund, Rauchgrau (Text/Linien), Akzent 1 und 2. Alles andere wird daraus berechnet.
    struct Palette
    {
        juce::Colour bg, smoke, a, b;
        bool light = false;
    };

    const Tokens& tokens (const Palette&);

    // Kontrastverhältnis nach WCAG (1..21)
    float contrast (juce::Colour fg, juce::Colour bg);

    //==============================================================================
    // Schriften
    enum Weight { Regular, Medium, SemiBold };

    juce::Font font (float size, Weight w = Regular, float tracking = trackNone);
    inline juce::Font label (float size)   { return font (size, Medium, trackLabel); }     // kleine gesperrte Beschriftung
    inline juce::Font caps (float size)    { return font (size, Medium, trackCaps); }      // Versalien, weit gesperrt
    inline juce::Font value (float size)   { return font (size, Medium); }                 // Zahlen (gleich breite Ziffern)
    juce::Font display (float size, float tracking = trackDisplay);                         // Michroma: Wortmarke, Titel

    // Breite eines Textes (für feste Layouts; nicht in paint() pro Bild aufrufen, sondern zwischenspeichern)
    float textWidth (const juce::Font&, const juce::String&);

    //==============================================================================
    // Tastatur-Fokus: die Marke erscheint nur, wenn mit der Tastatur navigiert wird (Tab), nicht nach einem Mausklick
    bool focusVisible();
    void setFocusVisible (bool);

    //==============================================================================
    // Gemeinsame Bausteine. k = Maßstab des Fensters (u in Pixeln).
    float px (float k);                                                    // eine Haarlinie in Pixeln (mindestens 1, ganze Pixel)

    // Glasfläche: durchscheinende Füllung, Schimmer von oben, feine Lichtkante. pop = dichteres Glas der kleinen Fenster.
    void drawGlass (juce::Graphics&, juce::Rectangle<float> bounds, float cornerRadius, const Tokens&, float k, bool pop = false);
    void drawGlass (juce::Graphics&, const juce::Path& shape, juce::Rectangle<float> bounds, const Tokens&, float k, bool pop = false);
    void drawPanelGround (juce::Graphics&, juce::Rectangle<float> bounds, const Tokens&, float k);
    // Kopf eines Feldes: Titel in der Display-Schrift links, optional eine Mikro-Angabe rechts, Haarlinie darunter
    void drawPanelHeader (juce::Graphics&, juce::Rectangle<float> area, const juce::String& title, const juce::String& right,
                          const Tokens&, float k);
    void drawSeparator (juce::Graphics&, float x0, float x1, float y, const Tokens&, float k);
    void drawVSeparator (juce::Graphics&, float x, float y0, float y1, const Tokens&, float k);
    void drawMicroLabel (juce::Graphics&, juce::Rectangle<float>, const juce::String&, const Tokens&, float k,
                         juce::Justification = juce::Justification::centredLeft);

    // Kasten eines Bedienelements: Umriss, füllt sich unter der Maus; aktiv = Akzent. Ohne Farbe lesbar (Rand wird kräftiger).
    void drawControlBox (juce::Graphics&, juce::Rectangle<float>, bool active, bool over, bool down, bool enabled,
                         const Tokens&, float k);
    void drawChip (juce::Graphics&, juce::Rectangle<float>, const juce::String& text, bool active, bool over, bool down,
                   bool enabled, const Tokens&, float k);
    // Taste mit Text: primary = die eine Hauptaktion eines Feldes
    void drawTextButton (juce::Graphics&, juce::Rectangle<float>, const juce::String& text, bool primary, bool over, bool down,
                         bool enabled, const Tokens&, float k);
    // Schalter: kleines Quadrat, das sich füllt
    void drawToggle (juce::Graphics&, juce::Rectangle<float>, bool on, bool over, const Tokens&, float k);
    void drawFocusMark (juce::Graphics&, juce::Rectangle<float>, const Tokens&, float k);
    // Eckmarken (vier feine Winkel) um ein Rechteck - z. B. die ausgewählte Kachel
    void drawCornerMarks (juce::Graphics&, juce::Rectangle<float>, float len, float thickness, juce::Colour);
    void drawChevron (juce::Graphics&, juce::Point<float> centre, float size, int direction, juce::Colour, float thickness);   // 0 unten, 1 rechts, 2 links, 3 oben

    // Textfeld im gemeinsamen Look (Farben, Rand, Fokus)
    void styleField (juce::TextEditor&, const Tokens&, float k, const juce::String& hint = {});
}
