#pragma once

#include <array>
#include <functional>
#include <juce_gui_basics/juce_gui_basics.h>
#include "shared/UiTokens.h"

// Ruhiger Hintergrund: Nebel aus weichen Lichtern, feine VHS-Linien. Reagiert auf Pegel und Makros
// (MOOD -> Helligkeit/Farbe, SPACE -> Weite, GRIT -> Linien, MOTION -> Bewegung).
// Schritt 1: einfache Fassung (Vektor, billig). Die volle Animation kommt mit der Oberfläche (Schritt 7).
namespace ayx::gui
{
    class NightBackground : public juce::Component
    {
    public:
        NightBackground() { setInterceptsMouseClicks (false, false); setOpaque (true); }

        void setPalette (const ui::Palette& p) { pal = p; repaint(); }
        // pro Bild (30 fps) aus dem Editor; zeichnet nur neu, wenn sich sichtbar etwas ändert
        void advance (float level, float mood, float space, float grit, float motion);
        // ein gespielter Ton: weiches Licht an der Stelle der Tonhöhe (0 = tief/links, 1 = hoch/rechts)
        void pulse (float x01, float strength);
        void paint (juce::Graphics&) override;

        // zeichnet die festen Flächen (Glas, Titel) des Editors über den Hintergrund, unter die Bedienelemente.
        // Das Ergebnis wird zwischengespeichert; nach einer Änderung (Größe, DETAIL, Preset) invalidatePanels() aufrufen.
        std::function<void (juce::Graphics&)> paintPanels;
        void invalidatePanels() { panelsValid = false; repaint(); }
        void resized() override { panelsValid = false; }

    private:
        ui::Palette pal;
        float lvl = 0.f, md = 0.5f, sp = 0.5f, gr = 0.5f, mo = 0.5f, t = 0.f;
        float drawnLvl = -1.f, drawnT = -1.f;
        struct Glow { float x = 0.f, y = 0.f, a = 0.f; };
        std::array<Glow, 12> glows {};
        int nextGlow = 0;
        juce::Image panels, fog;          // obere Schicht (Vignette, Glas, Titel) und Nebel in niedriger Auflösung
        bool panelsValid = false;
    };
}
