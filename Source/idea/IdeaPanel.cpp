#include "IdeaPanel.h"
#include "IdeaMidi.h"
#include "../music/idea/Theory.h"

using namespace ayx::idea;

namespace ayx::gui
{
    namespace
    {
        const ui::Tokens& tk (juce::Component& c) { return dynamic_cast<AyLookAndFeel&> (c.getLookAndFeel()).tk(); }

        // Maße der Piano-Roll (u, im Bereich)
        constexpr float rollX = 436.f, rollY = 86.f, rollW = 600.f, rollH = 388.f;
        constexpr float stripH = 18.f;
        constexpr std::array<float, 3> laneTop { 18.f, 144.f, 282.f };   // in der Roll
        constexpr std::array<float, 3> laneH { 116.f, 128.f, 106.f };

        juce::String signedText (int v) { return v > 0 ? "+" + juce::String (v) : juce::String (v); }
    }

    juce::Colour IdeaPanel::trackColour (int track)
    {
        static const juce::Colour c[3] = { juce::Colour (0xff9b8cff), juce::Colour (0xff6fd3ff), juce::Colour (0xffe58fd0) };
        return c[juce::jlimit (0, 2, track)];
    }

    //==============================================================================
    // Schieber ohne Parameter (DENSITY, LEVEL) – gleiches Bild wie die Fader der Hauptseite
    class IdeaPanel::MiniFader final : public juce::Slider
    {
    public:
        MiniFader (juce::String l, juce::String lw, juce::String rw, std::function<juce::String (int)> fmt)
            : juce::Slider (juce::Slider::LinearHorizontal, juce::Slider::NoTextBox), label (std::move (l)), leftWord (std::move (lw)),
              rightWord (std::move (rw)), format (std::move (fmt))
        {
            setRange (0.0, 100.0, 1.0);
            setDoubleClickReturnValue (true, 50.0);
        }

        void paint (juce::Graphics& g) override
        {
            const auto& t = tk (*this);
            const float kk = static_cast<float> (getHeight()) / 34.f;
            auto r = getLocalBounds().toFloat();
            const bool over = isMouseOverOrDragging();
            auto top = r.removeFromTop (15.f * kk);
            drawCaps (g, label, top, 10.5f * kk, over ? t.textHi : t.text, juce::Justification::centredLeft, ui::SemiBold);
            g.setFont (ui::value (10.5f * kk));
            g.setColour (t.textLo);
            g.drawText (format (juce::roundToInt (getValue())), top, juce::Justification::centredRight, false);
            auto track = r.removeFromTop (12.f * kk);
            const float y = track.getCentreY(), x0 = track.getX() + 5.f * kk, x1 = track.getRight() - 5.f * kk;
            const float pos = static_cast<float> (valueToProportionOfLength (getValue()));
            const float xp = x0 + (x1 - x0) * pos;
            g.setColour (t.hairline);
            g.fillRoundedRectangle ({ x0, y - 1.5f * kk, x1 - x0, 3.f * kk }, 1.5f * kk);
            g.setColour (t.accent);
            g.fillRoundedRectangle ({ x0, y - 1.5f * kk, xp - x0, 3.f * kk }, 1.5f * kk);
            g.setColour (t.textHi);
            const float d = (over ? 12.f : 10.f) * kk;
            g.fillEllipse (juce::Rectangle<float> (d, d).withCentre ({ xp, y }));
            auto words = r.removeFromTop (7.f * kk);
            drawCaps (g, leftWord, words, 8.f * kk, t.textLo, juce::Justification::centredLeft, ui::Medium);
            drawCaps (g, rightWord, words, 8.f * kk, t.textLo, juce::Justification::centredRight, ui::Medium);
        }

        juce::String label, leftWord, rightWord;
        std::function<juce::String (int)> format;
    };

    //==============================================================================
    // Auswahlfeld mit Beschriftung (KEY, SCALE, Klang, Verlauf): Klick öffnet eine Liste
    class IdeaPanel::PickBox final : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        explicit PickBox (juce::String cap) : caption (std::move (cap)) {}
        void setText (const juce::String& s) { if (s != text) { text = s; repaint(); } }
        const juce::String& getText() const noexcept { return text; }
        const juce::String& getCaption() const noexcept { return caption; }

        void paint (juce::Graphics& g) override
        {
            const auto& t = tk (*this);
            auto r = getLocalBounds().toFloat().reduced (0.5f);
            const float kk = r.getHeight() / 24.f;
            const bool over = isMouseOver();
            g.setColour (over ? t.fillHover : t.fill);
            g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
            auto inner = r.reduced (9.f * kk, 0.f);
            if (caption.isNotEmpty())
            {
                const float cw = ui::textWidth (ui::caps (9.5f * kk), caption) + 7.f * kk;
                drawCaps (g, caption, inner.removeFromLeft (cw), 9.5f * kk, t.textLo, juce::Justification::centredLeft, ui::SemiBold);
            }
            const float chev = 12.f * kk;
            ui::drawChevron (g, { inner.getRight() - chev * 0.5f, inner.getCentreY() }, 5.5f * kk, 0, over ? t.iconHi : t.icon, std::max (1.f, 1.2f * kk));
            inner.removeFromRight (chev + 2.f * kk);
            g.setFont (ui::font (11.f * kk, ui::Medium, ui::trackLabel));
            g.setColour (t.textHi);
            g.drawFittedText (text, inner.toNearestInt(), juce::Justification::centredLeft, 1, 0.85f);
        }
        void mouseDown (const juce::MouseEvent&) override { if (onClick) onClick(); }
        void mouseEnter (const juce::MouseEvent&) override { repaint(); }
        void mouseExit (const juce::MouseEvent&) override { repaint(); }

        // Tests: passt der Text ohne Stauchen?
        bool fits() const
        {
            const float kk = static_cast<float> (getHeight()) / 24.f;
            float avail = static_cast<float> (getWidth()) - 18.f * kk - 14.f * kk;
            if (caption.isNotEmpty()) avail -= ui::textWidth (ui::caps (9.5f * kk), caption) + 7.f * kk;
            return ui::textWidth (ui::font (11.f * kk, ui::Medium, ui::trackLabel), text) * 0.85f <= avail;
        }

        std::function<void()> onClick;

    private:
        juce::String caption, text;
    };

    //==============================================================================
    // Zahl mit − und + (Oktave, Transponieren, Tempo). Mitte ziehen = schneller ändern, Doppelklick = Standard.
    class IdeaPanel::Stepper final : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        Stepper (juce::String cap, int lo, int hi, int def, std::function<juce::String (int)> fmt)
            : caption (std::move (cap)), minV (lo), maxV (hi), defV (def), format (std::move (fmt)) { value = def; }

        void setValue (int v) { v = juce::jlimit (minV, maxV, v); if (v != value) { value = v; repaint(); } }
        int getValue() const noexcept { return value; }
        juce::String text() const { return caption + "  " + format (value); }

        void paint (juce::Graphics& g) override
        {
            const auto& t = tk (*this);
            auto r = getLocalBounds().toFloat().reduced (0.5f);
            const float kk = r.getHeight() / 22.f;
            g.setColour (isMouseOver() ? t.fillHover : t.fill);
            g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
            const float side = 22.f * kk, lw = std::max (1.f, 1.3f * kk), s = 4.f * kk;
            const auto lc = juce::Point<float> (r.getX() + side * 0.5f + 2.f * kk, r.getCentreY());
            const auto rc = juce::Point<float> (r.getRight() - side * 0.5f - 2.f * kk, r.getCentreY());
            g.setColour (value > minV ? t.icon : t.textOff);
            g.drawLine (lc.x - s, lc.y, lc.x + s, lc.y, lw);
            g.setColour (value < maxV ? t.icon : t.textOff);
            g.drawLine (rc.x - s, rc.y, rc.x + s, rc.y, lw);
            g.drawLine (rc.x, rc.y - s, rc.x, rc.y + s, lw);
            auto mid = r.reduced (side, 0.f);
            const float cw = ui::textWidth (ui::caps (9.5f * kk), caption) + 6.f * kk;
            const float vw = ui::textWidth (ui::value (11.f * kk), format (value));
            const float x0 = mid.getCentreX() - (cw + vw) * 0.5f;
            drawCaps (g, caption, { x0, mid.getY(), cw, mid.getHeight() }, 9.5f * kk, t.textLo, juce::Justification::centredLeft, ui::SemiBold);
            g.setFont (ui::value (11.f * kk));
            g.setColour (value == defV ? t.text : t.textHi);
            g.drawText (format (value), juce::Rectangle<float> (x0 + cw, mid.getY(), vw + 2.f, mid.getHeight()), juce::Justification::centredLeft, false);
        }

        bool fits() const
        {
            const float kk = static_cast<float> (getHeight()) / 22.f;
            const float need = ui::textWidth (ui::caps (9.5f * kk), caption) + 6.f * kk + ui::textWidth (ui::value (11.f * kk), format (maxV)) + 44.f * kk;
            return need <= static_cast<float> (getWidth());
        }

        void mouseDown (const juce::MouseEvent& e) override
        {
            dragStart = value;
            const float x = static_cast<float> (e.x), w = static_cast<float> (getWidth());
            if (x < w * 0.3f) set (value - 1);
            else if (x > w * 0.7f) set (value + 1);
        }
        void mouseDrag (const juce::MouseEvent& e) override
        {
            const float w = static_cast<float> (getWidth());
            if (e.getMouseDownX() < juce::roundToInt (w * 0.3f) || e.getMouseDownX() > juce::roundToInt (w * 0.7f)) return;
            set (dragStart - e.getDistanceFromDragStartY() / 4 + e.getDistanceFromDragStartX() / 6);
        }
        void mouseDoubleClick (const juce::MouseEvent& e) override
        {
            const float w = static_cast<float> (getWidth());
            if (e.x > juce::roundToInt (w * 0.3f) && e.x < juce::roundToInt (w * 0.7f)) set (defV);
        }
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& d) override { set (value + (d.deltaY > 0.f ? 1 : -1)); }
        void mouseEnter (const juce::MouseEvent&) override { repaint(); }
        void mouseExit (const juce::MouseEvent&) override { repaint(); }

        std::function<void (int)> onChange;

    private:
        void set (int v)
        {
            v = juce::jlimit (minV, maxV, v);
            if (v == value) return;
            value = v;
            repaint();
            if (onChange) onChange (value);
        }
        juce::String caption;
        int minV, maxV, defV, value = 0, dragStart = 0;
        std::function<juce::String (int)> format;
    };

    //==============================================================================
    class IdeaPanel::StarButton final : public juce::Button
    {
    public:
        StarButton() : juce::Button ("FAV") { setClickingTogglesState (false); }
        void paintButton (juce::Graphics& g, bool over, bool down) override
        {
            const auto& t = tk (*this);
            const auto r = getLocalBounds().toFloat();
            const float u = std::min (r.getWidth(), r.getHeight());
            juce::Path p;
            p.addStar (r.getCentre(), 5, u * 0.15f, u * 0.36f, 0.f);
            const bool on = getToggleState();
            if (on)
            {
                g.setColour (t.accent.withAlpha (down ? 0.7f : 1.f));
                g.fillPath (p);
            }
            g.setColour (on ? t.accent : (over ? t.iconHi : t.icon));
            g.strokePath (p, juce::PathStrokeType (std::max (1.f, u / 22.f), juce::PathStrokeType::curved));
        }
    };

    //==============================================================================
    // Griff zum Ziehen: legt beim Ziehen eine MIDI-Datei an und übergibt sie an den DAW
    class IdeaPanel::DragHandle final : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        explicit DragHandle (juce::String s) : text (std::move (s)) { setMouseCursor (juce::MouseCursor::DraggingHandCursor); }
        void paint (juce::Graphics& g) override
        {
            const auto& t = tk (*this);
            auto r = getLocalBounds().toFloat().reduced (0.5f);
            const float kk = r.getHeight() / 24.f;
            ui::drawControlBox (g, r, true, isMouseOver(), dragging, true, t, kk);
            // Griff: 2 x 3 Punkte
            const float gx = r.getX() + 12.f * kk, gy = r.getCentreY();
            g.setColour (t.accentText);
            for (int i = 0; i < 3; ++i)
                for (int j = 0; j < 2; ++j)
                    g.fillEllipse (juce::Rectangle<float> (2.4f * kk, 2.4f * kk).withCentre ({ gx + static_cast<float> (j) * 4.5f * kk, gy + static_cast<float> (i - 1) * 4.5f * kk }));
            drawCaps (g, text, r.withTrimmedLeft (22.f * kk), 10.5f * kk, t.textHi, juce::Justification::centred, ui::SemiBold);
        }
        bool fits() const
        {
            const float kk = static_cast<float> (getHeight()) / 24.f;
            return ui::textWidth (ui::caps (10.5f * kk), text) + 30.f * kk <= static_cast<float> (getWidth());
        }
        void mouseEnter (const juce::MouseEvent&) override { repaint(); }
        void mouseExit (const juce::MouseEvent&) override { repaint(); }
        void mouseDown (const juce::MouseEvent&) override { started = false; }
        void mouseUp (const juce::MouseEvent&) override { dragging = false; repaint(); }
        void mouseDrag (const juce::MouseEvent& e) override
        {
            if (started || e.getDistanceFromDragStart() < 4 || ! getFile) return;
            started = dragging = true;
            repaint();
            const auto f = getFile();
            if (f.existsAsFile())
                juce::DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this,
                                                                            [sp = juce::Component::SafePointer<DragHandle> (this)]
                                                                            { if (sp != nullptr) { sp->dragging = false; sp->repaint(); } });
        }
        std::function<juce::File()> getFile;

    private:
        juce::String text;
        bool started = false, dragging = false;
    };

    //==============================================================================
    // Hauptaktion (NEW IDEA, PLAY) und einfache Tasten (CHORDS, MELODY, ...)
    namespace
    {
        class ActionButton final : public juce::Button
        {
        public:
            ActionButton (const juce::String& s, bool isPrimary) : juce::Button (s), primary (isPrimary) {}
            void paintButton (juce::Graphics& g, bool over, bool down) override
            {
                const auto& t = tk (*this);
                const float kk = static_cast<float> (getHeight()) / 24.f;
                ui::drawTextButton (g, getLocalBounds().toFloat(), getButtonText(), primary || getToggleState(), over, down, isEnabled(), t, kk);
            }
            bool fits() const
            {
                const float kk = static_cast<float> (getHeight()) / 24.f;
                return ui::textWidth (ui::font (ui::tSmall * kk, ui::SemiBold, ui::trackLabel), getButtonText()) + 2.f * ui::sp1 * kk + 4.f * kk
                       <= static_cast<float> (getWidth());
            }
            bool primary;
        };
    }

    //==============================================================================
    // Mini-Piano-Roll: Akkordnamen, drei Spuren, Abspielmarke. Eine Spur ziehen = MIDI nur dieser Spur.
    class IdeaPanel::Roll final : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        explicit Roll (IdeaPanel& p) : owner (p) { setMouseCursor (juce::MouseCursor::DraggingHandCursor); }

        void invalidate() { cache = {}; repaint(); }
        void setPlayhead (bool on, double tick)
        {
            const float x = on ? tickX (tick) : -1.f;
            if (std::abs (x - playX) < 0.5f) return;
            playX = x;
            repaint();
        }

        float tickX (double tick) const
        {
            const float kk = owner.k;
            const float x0 = 6.f * kk, x1 = static_cast<float> (getWidth()) - 6.f * kk;
            return x0 + (x1 - x0) * static_cast<float> (tick / std::max (1, owner.totalTicks));
        }

        int laneAt (float y) const
        {
            for (int i = 0; i < 3; ++i)
                if (y >= laneTop[static_cast<size_t> (i)] * owner.k && y < (laneTop[static_cast<size_t> (i)] + laneH[static_cast<size_t> (i)]) * owner.k) return i;
            return -1;
        }

        void paint (juce::Graphics& g) override
        {
            if (cache.isNull() || cache.getWidth() != getWidth() || cache.getHeight() != getHeight())
            {
                cache = juce::Image (juce::Image::ARGB, std::max (1, getWidth()), std::max (1, getHeight()), true);
                juce::Graphics cg (cache);
                draw (cg);
            }
            g.drawImageAt (cache, 0, 0);
            if (playX >= 0.f)
            {
                const auto& t = tk (*this);
                g.setColour (t.textHi.withAlpha (0.85f));
                g.fillRect (juce::Rectangle<float> (playX - 0.75f * owner.k, laneTop[0] * owner.k - 2.f * owner.k, 1.5f * owner.k,
                                                    (laneTop[2] + laneH[2] - laneTop[0]) * owner.k + 2.f * owner.k));
            }
        }

        void mouseDown (const juce::MouseEvent& e) override { started = false; dragLane = laneAt (static_cast<float> (e.y)); }
        void mouseDrag (const juce::MouseEvent& e) override
        {
            if (started || dragLane < 0 || e.getDistanceFromDragStart() < 4) return;
            started = true;
            const auto f = owner.writeDrag (1 << dragLane);
            if (f.existsAsFile())
                juce::DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this);
        }

    private:
        void draw (juce::Graphics& g)
        {
            const auto& t = tk (*this);
            const float kk = owner.k;
            const float W = static_cast<float> (getWidth());
            const int total = std::max (1, owner.totalTicks);
            const int bars = total / ticksPerBar;

            // Akkordnamen
            g.setFont (ui::font (10.5f * kk, ui::SemiBold, ui::trackLabel));
            for (const auto& c : owner.chordLabels)
            {
                const float xa = tickX (c.start), xb = tickX (c.start + c.length);
                g.setColour (t.hairline);
                g.fillRect (juce::Rectangle<float> (xa, 3.f * kk, ui::px (kk), stripH * kk - 6.f * kk));
                g.setColour (t.textHi);
                g.drawFittedText (c.text, juce::Rectangle<float> (xa + 4.f * kk, 0.f, std::max (4.f, xb - xa - 6.f * kk), stripH * kk).toNearestInt(),
                                  juce::Justification::centredLeft, 1, 0.75f);
            }

            for (int lane = 0; lane < 3; ++lane)
            {
                const auto& L = owner.lanes[static_cast<size_t> (lane)];
                const juce::Rectangle<float> area (0.f, laneTop[static_cast<size_t> (lane)] * kk, W, laneH[static_cast<size_t> (lane)] * kk);
                g.setColour (t.well.withAlpha (0.55f));
                g.fillRoundedRectangle (area, ui::radius * kk);

                // Raster: Viertel fein, Takte deutlicher
                for (int q = 1; q < bars * 4; ++q)
                {
                    const float x = tickX (q * ticksPerQuarter);
                    g.setColour (q % 4 == 0 ? t.hairline : t.gridFaint);
                    g.fillRect (juce::Rectangle<float> (x, area.getY() + 3.f * kk, ui::px (kk), area.getHeight() - 6.f * kk));
                }

                const int span = std::max (1, L.hi - L.lo + 1);
                const float inner = area.getHeight() - 8.f * kk;
                const float rh = inner / static_cast<float> (span);
                auto yOf = [&] (int pitch) { return area.getBottom() - 4.f * kk - static_cast<float> (pitch - L.lo + 1) * rh; };
                const float alpha = L.muted ? 0.28f : 1.f;

                for (size_t i = 0; i < L.notes.size(); ++i)
                {
                    const auto& n = L.notes[i];
                    const float xa = tickX (n.start), xb = tickX (n.start + n.length);
                    const auto r = juce::Rectangle<float> (xa + 0.5f * kk, yOf (n.pitch), std::max (3.f * kk, xb - xa - 1.f * kk), std::max (2.f * kk, rh - 1.f * kk));
                    const float v = 0.55f + 0.45f * static_cast<float> (n.velocity) / 127.f;
                    g.setColour (L.colour.withAlpha (v * 0.75f * alpha));
                    g.fillRoundedRectangle (r, std::min (2.5f * kk, r.getHeight() * 0.5f));
                    g.setColour (L.colour.brighter (0.35f).withAlpha (0.9f * alpha));
                    g.drawRoundedRectangle (r, std::min (2.5f * kk, r.getHeight() * 0.5f), std::max (0.8f, 0.8f * kk));
                    if (n.slide && i + 1 < L.notes.size())
                    {
                        // Bass-Slide: feine Linie in den nächsten Ton
                        const auto& m = L.notes[i + 1];
                        g.setColour (L.colour.withAlpha (0.9f * alpha));
                        g.drawLine (tickX (m.start) - 1.f * kk, r.getCentreY(), tickX (m.start) + 4.f * kk, yOf (m.pitch) + (rh - 1.f * kk) * 0.5f,
                                    std::max (1.f, 1.2f * kk));
                    }
                }
                if (L.muted)
                    drawCaps (g, "MUTED", area.reduced (10.f * kk, 0.f), 10.5f * kk, t.textLo, juce::Justification::centredRight, ui::SemiBold);
                else if (L.notes.empty())
                    drawCaps (g, "NO NOTES", area.reduced (10.f * kk, 0.f), 10.5f * kk, t.textLo, juce::Justification::centredRight, ui::SemiBold);
            }
        }

        IdeaPanel& owner;
        juce::Image cache;
        float playX = -1.f;
        int dragLane = -1;
        bool started = false;
    };

    //==============================================================================
    template <typename T>
    T* IdeaPanel::make (T* c)
    {
        owned.emplace_back (c);
        addAndMakeVisible (c);
        return c;
    }

    IdeaPanel::IdeaPanel (AyjaxNightProcessor& p) : proc (p)
    {
        // KEY / SCALE
        keyBox = make (new PickBox ("KEY"));
        keyBox->setTooltip ("Key of the idea (root note).");
        keyBox->onClick = [this] { showKeyMenu(); };
        scaleBox = make (new PickBox ("SCALE"));
        scaleBox->setTooltip ("Scale: natural minor, harmonic minor, phrygian, dorian, minor pentatonic or major.");
        scaleBox->onClick = [this] { showScaleMenu(); };

        // STYLE / MOOD / LENGTH
        const auto& styles = defaultProfiles().styles;
        for (size_t i = 0; i < styles.size(); ++i)
        {
            auto* c = make (new Chip (styleName (static_cast<int> (i))));
            c->setClickingTogglesState (false);
            const int idx = static_cast<int> (i);
            c->onClick = [this, idx] { applySettings ([idx] (Settings& s) { s.style = idx; }); };
            styleChips.push_back (c);
        }
        if (styleChips.size() == 4)
        {
            styleChips[0]->setTooltip ("Soft, wide and floaty: long chords, calm melody.");
            styleChips[1]->setTooltip ("Classic trap: plucky chords, catchy melody, 808 with slides.");
            styleChips[2]->setTooltip ("Drill: sparse, dark and sliding, 3-3-2 bass.");
            styleChips[3]->setTooltip ("Emotional: sad chords, singing melody, slower.");
        }
        static const char* moodNames[3] = { "DARK", "SAD", "HYPE" };
        static const char* moodTips[3] = { "Darker chords and lower register.", "Softer, more open and melancholic.",
                                           "More energy: busier, higher, a major dominant now and then." };
        for (int i = 0; i < 3; ++i)
        {
            auto* c = make (new Chip (moodNames[i]));
            c->setClickingTogglesState (false);
            c->setTooltip (moodTips[i]);
            c->onClick = [this, i] { applySettings ([i] (Settings& s) { s.mood = static_cast<Mood> (i); }); };
            moodChips.push_back (c);
        }
        for (int b : { 2, 4, 8 })
        {
            auto* c = make (new Chip (juce::String (b) + " BARS"));
            c->setClickingTogglesState (false);
            c->setTooltip ("Length of the idea: " + juce::String (b) + " bars.");
            c->onClick = [this, b] { applySettings ([b] (Settings& s) { s.bars = b; }); };
            barChips.push_back (c);
        }

        density = make (new MiniFader ("DENSITY", "AIR", "BUSY", [] (int v) { return juce::String (v) + " %"; }));
        density->setTooltip ("How many notes: left = more air and rests, right = busier.\nDouble-click: back to 50 %.");
        density->onValueChange = [this] { if (! density->isMouseButtonDown()) applySettings ([this] (Settings& s) { s.density = juce::roundToInt (density->getValue()); }); };
        density->onDragEnd = [this] { applySettings ([this] (Settings& s) { s.density = juce::roundToInt (density->getValue()); }); };

        humanizeChip = make (new Chip ("HUMANIZE"));
        humanizeChip->setClickingTogglesState (false);
        humanizeChip->setTooltip ("Slightly loose timing and velocity (small, same every time).\nOff = every note exactly on the grid.");
        humanizeChip->onClick = [this] { change ([] (Session& s) { s.humanize = ! s.humanize; }); };

        // Vorschau
        bpm = make (new Stepper ("BPM", 60, 200, 140, [] (int v) { return juce::String (v); }));
        bpm->setTooltip ("Tempo of the preview (standalone). Click - or +, drag the number, or use the mouse wheel.");
        bpm->onChange = [this] (int v) { proc.setParamReal (params::Bpm, static_cast<float> (v)); };
        loopChip = make (new Chip ("LOOP"));
        loopChip->setClickingTogglesState (false);
        loopChip->setTooltip ("Loop the preview. Off = play the idea once.");
        loopChip->onClick = [this] { change ([] (Session& s) { s.loop = ! s.loop; }, false, false); };
        level = make (new MiniFader ("LEVEL", "QUIET", "LOUD", [] (int v) { return juce::String (v) + " %"; }));
        level->setDoubleClickReturnValue (true, 80.0);
        level->setTooltip ("Volume of the preview. The preview has its own voices - your MIDI notes are not touched.");
        level->onValueChange = [this] { change ([this] (Session& s) { s.level = juce::roundToInt (level->getValue()); }, false, true); };

        // Aktionen
        {
            auto* b = new ActionButton ("NEW IDEA", true);
            owned.emplace_back (b);
            addAndMakeVisible (b);
            b->setTooltip ("A new idea. Locked parts stay as they are.");
            b->onClick = [this] { change ([] (Session& s) { s.newIdea(); }); };
            newButton = b;
        }
        static const char* partTips[4] = { "New chords only (melody and bass follow the new chords).", "New melody only - same chords, same rhythm.",
                                           "New rhythm only: chord pattern and melody rhythm.", "New bass only: bass pattern and slides." };
        for (int i = 0; i < 4; ++i)
        {
            auto* b = new ActionButton (partName (static_cast<Part> (i)), false);
            owned.emplace_back (b);
            addAndMakeVisible (b);
            b->setTooltip (partTips[i]);
            b->onClick = [this, i] { change ([i] (Session& s) { s.renew (static_cast<Part> (i)); }); };
            partButtons[static_cast<size_t> (i)] = b;

            auto* lk = make (new Icon (Icon::Kind::Lock));
            lk->setClickingTogglesState (false);
            lk->setTooltip (juce::String ("Lock ") + juce::String (partName (static_cast<Part> (i))).toLowerCase() + ": NEW IDEA keeps it.");
            lk->onClick = [this, i] { change ([i] (Session& s) { s.setLocked (static_cast<Part> (i), ! s.isLocked (static_cast<Part> (i))); }, false, false); };
            lockIcons[static_cast<size_t> (i)] = lk;
        }
        {
            auto* b = new ActionButton ("PLAY", true);
            owned.emplace_back (b);
            addAndMakeVisible (b);
            b->setTooltip ("Play the idea with Night sounds (follows the song position when the DAW plays).");
            b->onClick = [this] { proc.setIdeaPlaying (! proc.isIdeaPlayRequested()); tick(); };
            playButton = b;
        }

        // Verlauf, Favorit, Seed, Export
        prevIcon = make (new Icon (Icon::Kind::Prev));
        prevIcon->setTooltip ("Previous idea");
        prevIcon->onClick = [this] { change ([] (Session& s) { s.back(); }); };
        nextIcon = make (new Icon (Icon::Kind::Next));
        nextIcon->setTooltip ("Next idea");
        nextIcon->onClick = [this] { change ([] (Session& s) { s.forward(); }); };
        historyBox = make (new PickBox ({}));
        historyBox->setTooltip ("The last 30 ideas (favorites are kept). Click for the list.");
        historyBox->onClick = [this] { showHistoryMenu(); };
        star = make (new StarButton());
        star->setTooltip ("Favorite: kept in the list and saved with the project.");
        star->onClick = [this] { change ([] (Session& s) { s.toggleFavorite(); }, false, false); };

        addAndMakeVisible (seed);
        seed.setTooltip ("Seed of this idea. Type a seed and press Enter to get the same idea again.\n"
                         "One number = all parts; four numbers (chords.melody.rhythm.bass) when parts were changed on their own.");
        seed.setInputRestrictions (23, "0123456789.");
        seed.onReturnKey = [this] { commitSeed(); };
        seed.onEscapeKey = [this] { resetSeed(); seed.giveAwayKeyboardFocus(); };
        seed.onFocusLost = [this] { resetSeed(); };
        copyChip = make (new Chip ("COPY"));
        copyChip->setClickingTogglesState (false);
        copyChip->setTooltip ("Copy the seed to the clipboard.");
        copyChip->onClick = [this] { juce::SystemClipboard::copyTextToClipboard (keyText); };

        dragAll = make (new DragHandle ("DRAG MIDI"));
        dragAll->setTooltip ("Drag into your DAW: a MIDI file with the tracks Chords, Melody and Bass.\n"
                             "To get one part only, drag its lane in the piano roll.");
        dragAll->getFile = [this] { return writeDrag (allTracksMask); };
        saveChip = make (new Chip ("SAVE"));
        saveChip->setClickingTogglesState (false);
        saveChip->setTooltip ("Save the idea as a MIDI file.");
        saveChip->onClick = [this] { saveMidi(); };

        // Spuren
        roll = make (new Roll (*this));
        roll->setTooltip ("Drag a lane into your DAW to get just that part as MIDI.");
        for (int t = 0; t < 3; ++t)
        {
            auto* m = make (new Chip ("M"));
            m->setClickingTogglesState (false);
            m->setTooltip ("Mute this track in the preview (the MIDI export keeps it).");
            m->onClick = [this, t] { change ([t] (Session& s) { s.track (t).mute = ! s.trackOptions (t).mute; }); };
            muteChips[static_cast<size_t> (t)] = m;

            auto* sb = make (new PickBox ({}));
            sb->setTooltip ("Night sound for the preview of this track.");
            sb->onClick = [this, t] { showSoundMenu (t); };
            soundBoxes[static_cast<size_t> (t)] = sb;

            auto* oc = make (new Stepper ("OCT", -2, 2, 0, [] (int v) { return signedText (v); }));
            oc->setTooltip ("Move this track up or down by octaves.");
            oc->onChange = [this, t] (int v) { change ([t, v] (Session& s) { s.track (t).octave = v; }); };
            octSteppers[static_cast<size_t> (t)] = oc;

            auto* tr = make (new Stepper ("SEMI", -12, 12, 0, [] (int v) { return signedText (v); }));
            tr->setTooltip ("Transpose this track in semitones.");
            tr->onChange = [this, t] (int v) { change ([t, v] (Session& s) { s.track (t).transpose = v; }); };
            trSteppers[static_cast<size_t> (t)] = tr;
        }

        refresh();
    }

    IdeaPanel::~IdeaPanel()
    {
        chooser.reset();
    }

    //==============================================================================
    void IdeaPanel::change (const std::function<void (Session&)>& f, bool pattern, bool sounds)
    {
        {
            const juce::ScopedLock sl (proc.ideaLock());
            f (proc.ideaSession());
        }
        proc.publishIdea (pattern, sounds);
        refresh();
    }

    void IdeaPanel::applySettings (const std::function<void (Settings&)>& f)
    {
        change ([&f] (Session& s)
        {
            auto st = s.settings();
            f (st);
            s.setSettings (st);
        });
    }

    void IdeaPanel::refresh()
    {
        Settings st;
        bool fav = false, back = false, fwd = false, hum = false, lp = true;
        int hp = 0, hs = 1, lvl = 80;
        std::array<bool, 4> lk {};
        std::array<TrackOptions, 3> opts;
        {
            const juce::ScopedLock sl (proc.ideaLock());
            const auto& s = proc.ideaSession();
            st = s.settings();
            keyText = s.keyText();
            fav = s.isFavorite();
            back = s.canBack();
            fwd = s.canForward();
            hp = s.historyPos();
            hs = s.historySize();
            hum = s.humanize;
            lp = s.loop;
            lvl = s.level;
            for (int i = 0; i < 4; ++i) lk[static_cast<size_t> (i)] = s.isLocked (static_cast<Part> (i));
            for (int t = 0; t < 3; ++t)
            {
                opts[static_cast<size_t> (t)] = s.trackOptions (t);
                auto& L = lanes[static_cast<size_t> (t)];
                L.notes = s.renderTrack (t);
                L.colour = trackColour (t);
                L.muted = opts[static_cast<size_t> (t)].mute;
            }
            const auto& idea = s.idea();
            totalTicks = idea.totalTicks();
            chordLabels.clear();
            for (const auto& c : idea.chords) chordLabels.push_back ({ c.start, c.length, juce::String (chordSymbol (c)) });
            info1 = s.describe();
            info2 = juce::String (idea.candidates) + " melodies compared  ·  best score " + juce::String (idea.score.total);
            seenSerial = s.changeSerial();
        }

        // Tonbereich je Spur (mindestens eine Oktave)
        for (auto& L : lanes)
        {
            int lo = 127, hi = 0;
            for (const auto& n : L.notes) { lo = std::min (lo, n.pitch); hi = std::max (hi, n.pitch); }
            if (L.notes.empty()) { lo = 48; hi = 60; }
            lo -= 1; hi += 1;
            if (hi - lo < 12) { const int c = (lo + hi) / 2; lo = c - 6; hi = lo + 12; }
            L.lo = lo; L.hi = hi;
        }

        keyBox->setText (rootName (st.root));
        scaleBox->setText (scaleName (st.scale));
        for (size_t i = 0; i < styleChips.size(); ++i) styleChips[i]->setToggleState (static_cast<int> (i) == st.style, juce::dontSendNotification);
        for (size_t i = 0; i < moodChips.size(); ++i) moodChips[i]->setToggleState (static_cast<int> (i) == static_cast<int> (st.mood), juce::dontSendNotification);
        for (size_t i = 0; i < barChips.size(); ++i) barChips[i]->setToggleState ((2 << i) == st.bars, juce::dontSendNotification);
        if (! density->isMouseButtonDown()) density->setValue (st.density, juce::dontSendNotification);
        if (! level->isMouseButtonDown()) level->setValue (lvl, juce::dontSendNotification);
        humanizeChip->setToggleState (hum, juce::dontSendNotification);
        loopChip->setToggleState (lp, juce::dontSendNotification);
        for (size_t i = 0; i < 4; ++i) lockIcons[i]->setToggleState (lk[i], juce::dontSendNotification);
        prevIcon->setEnabled (back);
        nextIcon->setEnabled (fwd);
        historyBox->setText (juce::String (hp + 1) + " / " + juce::String (hs));
        star->setToggleState (fav, juce::dontSendNotification);
        if (! seed.hasKeyboardFocus (false)) resetSeed();
        for (size_t t = 0; t < 3; ++t)
        {
            muteChips[t]->setToggleState (opts[t].mute, juce::dontSendNotification);
            soundBoxes[t]->setText (opts[t].sound.isEmpty() ? juce::String ("THIS PATCH") : opts[t].sound);
            octSteppers[t]->setValue (opts[t].octave);
            trSteppers[t]->setValue (opts[t].transpose);
        }
        roll->invalidate();
        repaint();
    }

    void IdeaPanel::tick()
    {
        const bool req = proc.isIdeaPlayRequested();
        if (playButton->getToggleState() != req)
        {
            playButton->setButtonText (req ? "STOP" : "PLAY");
            playButton->setToggleState (req, juce::dontSendNotification);
        }
        roll->setPlayhead (proc.isIdeaRunning(), proc.ideaPlayTick());

        bool changed = false;
        {
            const juce::ScopedLock sl (proc.ideaLock());
            changed = proc.ideaSession().changeSerial() != seenSerial;
        }
        if (changed) refresh();

        const bool standalone = proc.isStandaloneApp();
        bpm->setVisible (standalone);
        if (standalone) bpm->setValue (juce::roundToInt (proc.getParamReal (params::Bpm)));
        const juce::String tt = standalone ? juce::String ("OWN TEMPO")
                                           : (proc.isIdeaFollowingHost() ? juce::String ("SYNCED TO HOST  ") + juce::String (juce::roundToInt (proc.currentBpm())) + " BPM"
                                                                         : (proc.hostHasTempo() ? juce::String ("HOST TEMPO  ") : juce::String ("TEMPO  "))
                                                                               + juce::String (juce::roundToInt (proc.currentBpm())) + " BPM");
        if (tt != tempoText)
        {
            tempoText = tt;
            repaint (juce::Rectangle<float> (0.f, 320.f * k, 292.f * k, 56.f * k).toNearestInt());
        }
    }

    //==============================================================================
    void IdeaPanel::setScale (float scale)
    {
        k = scale;
        resized();
    }

    void IdeaPanel::place (juce::Component& c, float x, float y, float w, float h)
    {
        c.setBounds (juce::Rectangle<float> (x * k, y * k, w * k, h * k).toNearestInt());
    }

    void IdeaPanel::resized()
    {
        // links
        place (*keyBox, 16.f, 44.f, 86.f, 24.f);
        place (*scaleBox, 108.f, 44.f, 168.f, 24.f);
        {
            const float cw = (260.f - 3.f * 6.f) / 4.f;
            for (size_t i = 0; i < styleChips.size(); ++i) place (*styleChips[i], 16.f + static_cast<float> (i) * (cw + 6.f), 96.f, cw, 24.f);
        }
        {
            const float cw = (260.f - 2.f * 6.f) / 3.f;
            for (size_t i = 0; i < moodChips.size(); ++i) place (*moodChips[i], 16.f + static_cast<float> (i) * (cw + 6.f), 146.f, cw, 24.f);
            for (size_t i = 0; i < barChips.size(); ++i) place (*barChips[i], 16.f + static_cast<float> (i) * (cw + 6.f), 196.f, cw, 24.f);
        }
        place (*density, 16.f, 232.f, 260.f, 34.f);
        place (*humanizeChip, 16.f, 276.f, 124.f, 24.f);
        place (*bpm, 16.f, 344.f, 124.f, 24.f);
        place (*loopChip, 152.f, 344.f, 124.f, 24.f);
        place (*level, 16.f, 380.f, 260.f, 34.f);

        // oben rechts
        place (*newButton, 308.f, 14.f, 132.f, 28.f);
        for (size_t i = 0; i < 4; ++i)
        {
            const float x = 456.f + static_cast<float> (i) * 118.f;
            place (*partButtons[i], x, 16.f, 84.f, 24.f);
            place (*lockIcons[i], x + 86.f, 16.f, 24.f, 24.f);
        }
        place (*playButton, 932.f, 14.f, 104.f, 28.f);

        // Verlauf, Seed, Export
        place (*prevIcon, 308.f, 52.f, 24.f, 24.f);
        place (*historyBox, 336.f, 52.f, 78.f, 24.f);
        place (*nextIcon, 418.f, 52.f, 24.f, 24.f);
        place (*star, 448.f, 52.f, 24.f, 24.f);
        place (seed, 528.f, 52.f, 156.f, 24.f);
        place (*copyChip, 690.f, 52.f, 56.f, 24.f);
        place (*dragAll, 832.f, 52.f, 120.f, 24.f);
        place (*saveChip, 960.f, 52.f, 76.f, 24.f);

        // Roll und Spurköpfe
        place (*roll, rollX, rollY, rollW, rollH);
        for (size_t t = 0; t < 3; ++t)
        {
            const float y = rollY + laneTop[t];
            place (*muteChips[t], 400.f, y, 28.f, 20.f);
            place (*soundBoxes[t], 308.f, y + 24.f, 120.f, 24.f);
            place (*octSteppers[t], 308.f, y + 52.f, 120.f, 22.f);
            place (*trSteppers[t], 308.f, y + 78.f, 120.f, 22.f);
        }

        const auto& t = tk (*this);
        ui::styleField (seed, t, k, "seed");
        seed.setFont (ui::value (11.5f * k));
        seed.setJustification (juce::Justification::centred);
        seed.setIndents (juce::roundToInt (4.f * k), 0);
        seed.applyFontToAllText (ui::value (11.5f * k));
        roll->invalidate();
    }

    void IdeaPanel::paint (juce::Graphics& g)
    {
        const auto& t = tk (*this);
        auto R = [this] (float x, float y, float w, float h) { return juce::Rectangle<float> (x * k, y * k, w * k, h * k); };
        ui::drawGlass (g, R (0.f, 0.f, baseW, baseH), ui::radiusPanel * k, t, k);
        ui::drawVSeparator (g, 292.f * k, 14.f * k, 474.f * k, t, k);

        g.setFont (ui::display (13.f * k));
        g.setColour (t.textHi);
        g.drawText ("IDEA", R (16.f, 12.f, 120.f, 24.f), juce::Justification::centredLeft, false);

        auto caption = [&] (const juce::String& s, float y) { drawCaps (g, s, R (16.f, y, 260.f, 14.f), 10.5f * k, t.textLo, juce::Justification::centredLeft, ui::SemiBold); };
        caption ("STYLE", 78.f);
        caption ("MOOD", 128.f);
        caption ("LENGTH", 178.f);
        ui::drawSeparator (g, 16.f * k, 276.f * k, 314.f * k, t, k);
        caption ("PREVIEW", 326.f);
        drawCaps (g, tempoText, R (90.f, 326.f, 186.f, 14.f), 9.5f * k, t.textLo, juce::Justification::centredRight, ui::Medium);
        if (! proc.isStandaloneApp())
            drawCaps (g, "TEMPO FROM DAW", R (16.f, 344.f, 124.f, 24.f), 9.5f * k, t.textLo, juce::Justification::centredLeft, ui::Medium);

        ui::drawSeparator (g, 16.f * k, 276.f * k, 426.f * k, t, k);
        g.setFont (ui::font (10.5f * k, ui::Medium, ui::trackLabel));
        g.setColour (t.text);
        g.drawFittedText (info1, R (16.f, 434.f, 260.f, 16.f).toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
        g.setColour (t.textLo);
        g.drawFittedText (info2, R (16.f, 452.f, 260.f, 16.f).toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);

        drawCaps (g, "SEED", R (482.f, 52.f, 44.f, 24.f), 9.5f * k, t.textLo, juce::Justification::centredLeft, ui::SemiBold);

        // Spurnamen mit Farbpunkt
        for (size_t i = 0; i < 3; ++i)
        {
            const float y = rollY + laneTop[i];
            g.setColour (trackColour (static_cast<int> (i)).withAlpha (lanes[i].muted ? 0.35f : 1.f));
            g.fillEllipse (R (310.f, y + 6.f, 8.f, 8.f));
            drawCaps (g, juce::String (trackName (static_cast<int> (i))).toUpperCase(), R (324.f, y, 74.f, 20.f), 10.5f * k,
                      lanes[i].muted ? t.textLo : t.textHi, juce::Justification::centredLeft, ui::SemiBold);
        }
    }

    //==============================================================================
    void IdeaPanel::showKeyMenu()
    {
        juce::PopupMenu m;
        const int cur = [this] { const juce::ScopedLock sl (proc.ideaLock()); return proc.ideaSession().settings().root; }();
        for (int i = 0; i < 12; ++i) m.addItem (i + 1, rootName (i), true, i == cur);
        m.setLookAndFeel (&getLookAndFeel());
        juce::Component::SafePointer<IdeaPanel> sp (this);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (keyBox), [sp] (int r)
        {
            if (sp == nullptr || r <= 0) return;
            sp->applySettings ([r] (Settings& s) { s.root = r - 1; });
        });
    }

    void IdeaPanel::showScaleMenu()
    {
        juce::PopupMenu m;
        const int cur = [this] { const juce::ScopedLock sl (proc.ideaLock()); return static_cast<int> (proc.ideaSession().settings().scale); }();
        for (int i = 0; i < static_cast<int> (Scale::count); ++i) m.addItem (i + 1, scaleName (static_cast<Scale> (i)), true, i == cur);
        m.setLookAndFeel (&getLookAndFeel());
        juce::Component::SafePointer<IdeaPanel> sp (this);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (scaleBox), [sp] (int r)
        {
            if (sp == nullptr || r <= 0) return;
            sp->applySettings ([r] (Settings& s) { s.scale = static_cast<Scale> (r - 1); });
        });
    }

    void IdeaPanel::showSoundMenu (int track)
    {
        const auto names = AyjaxNightProcessor::ideaSoundChoices (track);
        const juce::String cur = [this, track] { const juce::ScopedLock sl (proc.ideaLock()); return proc.ideaSession().trackOptions (track).sound; }();
        juce::PopupMenu m;
        m.addItem (1, "This patch (the sound you set up)", true, cur.isEmpty());
        juce::String lastCat;
        for (int i = 0; i < names.size(); ++i)
        {
            const int pi = PresetLibrary::indexOf (names[i]);
            const auto cat = pi >= 0 ? PresetLibrary::factory().getReference (pi).category : juce::String();
            if (cat != lastCat) { m.addSectionHeader (cat.toUpperCase()); lastCat = cat; }
            m.addItem (100 + i, names[i], true, names[i] == cur);
        }
        m.setLookAndFeel (&getLookAndFeel());
        juce::Component::SafePointer<IdeaPanel> sp (this);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (soundBoxes[static_cast<size_t> (track)]), [sp, names, track] (int r)
        {
            if (sp == nullptr || r <= 0) return;
            const juce::String name = r == 1 ? juce::String() : names[r - 100];
            sp->change ([track, name] (Session& s) { s.track (track).sound = name; }, false, true);
        });
    }

    void IdeaPanel::showHistoryMenu()
    {
        juce::PopupMenu m;
        int cur = 0;
        juce::StringArray texts;
        juce::Array<bool> favs;
        {
            const juce::ScopedLock sl (proc.ideaLock());
            const auto& s = proc.ideaSession();
            cur = s.historyPos();
            for (int i = 0; i < s.historySize(); ++i)
            {
                const auto& e = s.entry (i);
                texts.add (juce::String (i + 1) + "   " + rootName (e.settings.root) + (e.settings.scale == Scale::Major ? "" : "m") + "  "
                           + styleName (e.settings.style) + "  " + juce::String (moodName (e.settings.mood)).toUpperCase() + "   " + juce::String (e.key.toString()));
                favs.add (e.favorite);
            }
        }
        bool anyFav = false;
        for (int i = texts.size(); --i >= 0;) anyFav = anyFav || favs[i];
        if (anyFav)
        {
            m.addSectionHeader ("FAVORITES");
            for (int i = texts.size(); --i >= 0;) if (favs[i]) m.addItem (1000 + i, texts[i], true, i == cur);
        }
        m.addSectionHeader ("RECENT IDEAS");
        for (int i = texts.size(); --i >= 0;) m.addItem (1 + i, texts[i], true, i == cur);
        m.setLookAndFeel (&getLookAndFeel());
        juce::Component::SafePointer<IdeaPanel> sp (this);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (historyBox), [sp] (int r)
        {
            if (sp == nullptr || r <= 0) return;
            const int idx = r >= 1000 ? r - 1000 : r - 1;
            sp->change ([idx] (Session& s) { s.jumpTo (idx); });
        });
    }

    void IdeaPanel::resetSeed()
    {
        if (seedBad) { seedBad = false; seed.applyColourToAllText (tk (*this).textHi, true); }
        seed.setText (keyText, false);
    }

    void IdeaPanel::commitSeed()
    {
        bool ok = false;
        {
            const juce::ScopedLock sl (proc.ideaLock());
            ok = proc.ideaSession().setKeyText (seed.getText());
        }
        if (! ok)
        {
            seedBad = true;
            seed.applyColourToAllText (tk (*this).signal);
            return;
        }
        proc.publishIdea();
        seed.giveAwayKeyboardFocus();
        refresh();
    }

    bool IdeaPanel::writeFile (const juce::File& f)
    {
        const juce::ScopedLock sl (proc.ideaLock());
        return writeMidi (proc.ideaSession(), proc.currentBpm(), allTracksMask, f);
    }

    juce::File IdeaPanel::writeDrag (int trackMask)
    {
        const juce::ScopedLock sl (proc.ideaLock());
        return writeDragFile (proc.ideaSession(), proc.currentBpm(), trackMask);
    }

    void IdeaPanel::saveMidi()
    {
        juce::String stem;
        {
            const juce::ScopedLock sl (proc.ideaLock());
            stem = proc.ideaSession().fileStem();
        }
        const auto start = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile (juce::File::createLegalFileName (stem + ".mid"));
        chooser = std::make_unique<juce::FileChooser> ("Save the idea as MIDI", start, "*.mid");
        juce::Component::SafePointer<IdeaPanel> sp (this);
        chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                                  | juce::FileBrowserComponent::warnAboutOverwriting,
                              [sp] (const juce::FileChooser& fc)
                              {
                                  auto f = fc.getResult();
                                  auto* self = sp.getComponent();
                                  if (self == nullptr || f == juce::File()) return;
                                  f = f.withFileExtension (".mid");
                                  self->writeFile (f);
                              });
    }

    //==============================================================================
    void IdeaPanel::clickNewIdeaForTests() { if (newButton->onClick) newButton->onClick(); }
    void IdeaPanel::clickRenewForTests (int part) { auto* b = partButtons[static_cast<size_t> (juce::jlimit (0, 3, part))]; if (b->onClick) b->onClick(); }
    juce::String IdeaPanel::seedTextForTests() const { return seed.getText(); }

    juce::String IdeaPanel::layoutReport() const
    {
        juce::String problems;
        std::vector<juce::Component*> vis;
        for (auto* c : getChildren()) if (c->isVisible()) vis.push_back (c);
        auto name = [] (juce::Component* c) -> juce::String
        {
            if (auto* b = dynamic_cast<juce::Button*> (c)) return b->getButtonText();
            if (auto* pb = dynamic_cast<PickBox*> (c)) return pb->getCaption() + ":" + pb->getText();
            if (auto* st = dynamic_cast<Stepper*> (c)) return st->text();
            if (auto* f = dynamic_cast<MiniFader*> (c)) return f->label;
            if (dynamic_cast<juce::TextEditor*> (c) != nullptr) return "seed";
            if (dynamic_cast<Roll*> (c) != nullptr) return "roll";
            if (dynamic_cast<DragHandle*> (c) != nullptr) return "drag";
            return c->getName();
        };
        const auto inside = getLocalBounds();
        for (auto* c : vis)
            if (! inside.contains (c->getBounds())) problems << "outside: " << name (c) << c->getBounds().toString() << "; ";
        for (size_t i = 0; i < vis.size(); ++i)
            for (size_t j = i + 1; j < vis.size(); ++j)
                if (vis[i]->getBounds().intersects (vis[j]->getBounds()))
                    problems << "overlap: " << name (vis[i]) << " / " << name (vis[j]) << "; ";

        // abgeschnittener Text
        for (auto* c : vis)
        {
            bool ok = true;
            if (auto* ch = dynamic_cast<Chip*> (c))
            {
                const float kk = static_cast<float> (c->getHeight()) / 22.f;
                ok = ui::textWidth (ui::caps (10.5f * kk), ch->getButtonText()) + 8.f * kk <= static_cast<float> (c->getWidth());
            }
            else if (auto* ab = dynamic_cast<ActionButton*> (c)) ok = ab->fits();
            else if (auto* pb = dynamic_cast<PickBox*> (c)) ok = pb->fits();
            else if (auto* st = dynamic_cast<Stepper*> (c)) ok = st->fits();
            else if (auto* dh = dynamic_cast<DragHandle*> (c)) ok = dh->fits();
            else if (dynamic_cast<juce::TextEditor*> (c) != nullptr)
                ok = ui::textWidth (ui::value (11.5f * k), "88888.88888.88888.88888") + 10.f * k <= static_cast<float> (c->getWidth());
            if (! ok) problems << "text cut: " << name (c) << "; ";
        }
        // STOP passt auch (gleiche Taste)
        {
            const float kk = static_cast<float> (playButton->getHeight()) / 24.f;
            if (ui::textWidth (ui::font (ui::tSmall * kk, ui::SemiBold, ui::trackLabel), "STOP") + 12.f * kk > static_cast<float> (playButton->getWidth()))
                problems << "text cut: STOP; ";
        }
        return problems;
    }
}
