#include "NightBackground.h"

#include <cmath>

namespace ayx::gui
{
    void NightBackground::advance (float level, float mood, float space, float grit, float motion)
    {
        lvl += (level - lvl) * (level > lvl ? 0.5f : 0.08f);
        md = mood; sp = space; gr = grit; mo = motion;
        t += 0.004f + 0.02f * mo;
        bool glowing = false;
        for (auto& gl : glows) { if (gl.a > 0.f) { gl.a = std::max (0.f, gl.a - 0.025f); gl.y -= 0.002f; glowing = true; } }
        // nur neu zeichnen, wenn sich etwas sichtbar bewegt hat (sonst keine Rechenzeit)
        if (glowing || std::abs (lvl - drawnLvl) > 0.01f || std::abs (t - drawnT) > 0.02f)
            repaint();
    }

    void NightBackground::pulse (float x01, float strength)
    {
        auto& gl = glows[static_cast<size_t> (nextGlow)];
        nextGlow = (nextGlow + 1) % static_cast<int> (glows.size());
        gl.x = std::clamp (x01, 0.f, 1.f);
        gl.y = 0.62f + 0.08f * std::sin (x01 * 17.f);
        gl.a = std::clamp (strength, 0.f, 1.f);
    }

    void NightBackground::paint (juce::Graphics& g)
    {
        drawnLvl = lvl; drawnT = t;
        const auto r = getLocalBounds().toFloat();
        const float w = r.getWidth(), h = r.getHeight();
        if (w < 1.f || h < 1.f) return;

        // Grund: fast schwarz, oben ein Hauch kühler
        g.setGradientFill (juce::ColourGradient (pal.bg.interpolatedWith (pal.b, 0.035f + 0.03f * md), 0.f, 0.f,
                                                 pal.bg.darker (0.3f), 0.f, h, false));
        g.fillAll();

        // Nebel: drei weiche Lichter in einem kleinen Bild (1/6 Auflösung), weich hochskaliert - billig zu rechnen
        {
            const int fw = std::max (8, static_cast<int> (w / 6.f)), fh = std::max (8, static_cast<int> (h / 6.f));
            if (fog.getWidth() != fw || fog.getHeight() != fh) fog = juce::Image (juce::Image::ARGB, fw, fh, true);
            fog.clear (fog.getBounds());
            juce::Graphics fg (fog);
            const float glow = 0.05f + 0.07f * md + 0.10f * std::min (1.f, lvl * 2.2f);
            const float spread = 0.32f + 0.25f * sp;
            struct Blob { float x, y, phase, speed; juce::Colour c; };
            const Blob blobs[3] = {
                { 0.30f, 0.38f, 0.0f, 1.0f, pal.a },
                { 0.72f, 0.30f, 2.1f, 0.7f, pal.b },
                { 0.52f, 0.72f, 4.2f, 0.85f, pal.a.interpolatedWith (pal.b, 0.5f) } };
            const float W = static_cast<float> (fw), H = static_cast<float> (fh);
            for (const auto& b : blobs)
            {
                const float cx = (b.x + 0.06f * std::sin (t * b.speed + b.phase)) * W;
                const float cy = (b.y + 0.05f * std::cos (t * b.speed * 0.8f + b.phase)) * H;
                const float rad = spread * W;
                juce::ColourGradient rg (b.c.withAlpha (glow), cx, cy, b.c.withAlpha (0.f), cx + rad, cy, true);
                fg.setGradientFill (rg);
                fg.fillEllipse (cx - rad, cy - rad * 0.75f, rad * 2.f, rad * 1.5f);
            }
            // Töne: weiche Lichter, die nach oben verglimmen
            for (const auto& gl : glows)
            {
                if (gl.a <= 0.f) continue;
                const float cx = gl.x * W, cy = gl.y * H, rad = 0.12f * W;
                const auto col = pal.a.interpolatedWith (pal.b, gl.x);
                juce::ColourGradient rg (col.withAlpha (0.22f * gl.a), cx, cy, col.withAlpha (0.f), cx + rad, cy, true);
                fg.setGradientFill (rg);
                fg.fillEllipse (cx - rad, cy - rad, rad * 2.f, rad * 2.f);
            }
            g.setImageResamplingQuality (juce::Graphics::mediumResamplingQuality);
            g.setOpacity (1.f);
            g.drawImage (fog, r);
        }

        // VHS-Linien: feine waagerechte Linien, dichter und sichtbarer mit GRIT
        {
            const float lineAlpha = 0.012f + 0.035f * gr;
            const float gap = std::max (3.f, h / (90.f + 110.f * gr));
            g.setColour (juce::Colours::white.withAlpha (lineAlpha));
            const float off = std::fmod (t * 14.f, gap);
            juce::RectangleList<float> lines;
            for (float y = off; y < h; y += gap) lines.addWithoutMerging ({ 0.f, std::floor (y), w, 1.f });
            g.fillRectList (lines);
        }

        // obere Schicht (Vignette, Glasflächen, Titel): nur neu zeichnen, wenn sich etwas geändert hat
        if (! panelsValid || panels.getWidth() != getWidth() || panels.getHeight() != getHeight())
        {
            panels = juce::Image (juce::Image::ARGB, getWidth(), getHeight(), true);
            juce::Graphics pg (panels);
            juce::ColourGradient vig (juce::Colours::transparentBlack, w * 0.5f, h * 0.45f, juce::Colours::black.withAlpha (0.55f), 0.f, h * 1.05f, true);
            pg.setGradientFill (vig);
            pg.fillAll();
            if (paintPanels) paintPanels (pg);
            panelsValid = true;
        }
        g.setOpacity (1.f);              // Bilder werden mit der Deckkraft der aktuellen Farbe gezeichnet - hier voll
        g.drawImageAt (panels, 0, 0);
    }
}
