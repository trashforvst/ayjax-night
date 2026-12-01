#pragma once

#include <functional>
#include <juce_gui_basics/juce_gui_basics.h>
#include "music/Idea.h"
#include "shared/AyLookAndFeel.h"

// Kleine Pianorolle der IDEA-Melodie mit Abspielposition. Ziehen startet Drag & Drop der MIDI-Datei in die DAW.
namespace ayx::gui
{
    class IdeaView : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        IdeaView() { setTooltip ("The IDEA melody. Drag it into your DAW as a MIDI clip."); setMouseCursor (juce::MouseCursor::DraggingHandCursor); }

        void setPattern (const music::IdeaPattern& p) { if (! (p == pattern)) { pattern = p; repaint(); } }
        void setPosition (float steps) { if (std::abs (steps - pos) > 0.05f) { pos = steps; repaint(); } }
        std::function<void()> onDragOut;

        void paint (juce::Graphics& g) override
        {
            const auto& t = dynamic_cast<AyLookAndFeel&> (getLookAndFeel()).tk();
            const auto& pal = dynamic_cast<AyLookAndFeel&> (getLookAndFeel()).getPalette();
            auto r = getLocalBounds().toFloat();
            g.setColour (juce::Colours::black.withAlpha (0.35f));
            g.fillRoundedRectangle (r, 8.f);
            r = r.reduced (6.f, 6.f);
            const int total = std::max (16, pattern.totalSteps());
            int lo = 127, hi = 0;
            for (int i = 0; i < pattern.count; ++i) { lo = std::min (lo, pattern.notes[static_cast<size_t> (i)].note); hi = std::max (hi, pattern.notes[static_cast<size_t> (i)].note); }
            if (lo > hi) { lo = 60; hi = 72; }
            lo -= 2; hi += 2;
            const float rowH = r.getHeight() / static_cast<float> (hi - lo + 1);
            const float stepW = r.getWidth() / static_cast<float> (total);
            // Raster: Takte und Viertel
            for (int s = 0; s <= total; s += 4)
            {
                g.setColour (juce::Colours::white.withAlpha (s % 16 == 0 ? 0.12f : 0.04f));
                g.fillRect (r.getX() + static_cast<float> (s) * stepW, r.getY(), 1.f, r.getHeight());
            }
            for (int i = 0; i < pattern.count; ++i)
            {
                const auto& n = pattern.notes[static_cast<size_t> (i)];
                const juce::Rectangle<float> nr (r.getX() + static_cast<float> (n.step) * stepW + 1.f, r.getBottom() - static_cast<float> (n.note - lo + 1) * rowH,
                                                 std::max (2.f, static_cast<float> (n.length) * stepW - 2.f), std::max (2.f, rowH - 1.f));
                const bool playing = pos >= static_cast<float> (n.step) && pos < static_cast<float> (n.step + n.length);
                g.setColour ((playing ? pal.b : pal.a).withAlpha (0.45f + 0.5f * n.velocity));
                g.fillRoundedRectangle (nr, std::min (3.f, nr.getHeight() * 0.4f));
            }
            if (pos >= 0.f)
            {
                g.setColour (t.textHi.withAlpha (0.8f));
                g.fillRect (r.getX() + pos * stepW, r.getY(), 1.5f, r.getHeight());
            }
        }

        void mouseDrag (const juce::MouseEvent& e) override
        {
            if (! dragging && e.getDistanceFromDragStart() > 6 && onDragOut) { dragging = true; onDragOut(); }
        }
        void mouseUp (const juce::MouseEvent&) override { dragging = false; }

    private:
        music::IdeaPattern pattern;
        float pos = -1.f;
        bool dragging = false;
    };
}
