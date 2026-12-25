#pragma once

#include <array>
#include <memory>
#include <vector>
#include "PluginProcessor.h"
#include "ui/Widgets.h"
#include "ui/Controls.h"
#include "ui/Keyboard.h"
#include "ui/NightBackground.h"
#include "ui/PresetBrowser.h"
#include "idea/IdeaPanel.h"

// Oberfläche von AYJAX NIGHT (v2) - so wenig wie möglich auf der Hauptseite:
//   Kopf:   Wortmarke, Preset (Pfeile, Name -> Browser mit Suche, Würfel), EDIT, Pegel
//   links:  SOUND A und SOUND B - je eine Karte: Engine, ein Satz Erklärung, ein Bild, drei Regler
//   Mitte:  das XY-Feld (X = MOOD dunkel/hell, Y = SPACE trocken/riesig), darunter BLEND, GRIT, MOTION
//   rechts: CHORDS (Scale Lock, Akkord-Raster, Strum, Humanize) und ATMOS (Geräusch-Ebene) + OUTPUT
//   unten:  Tastatur (Skala hervorgehoben)
//   EDIT:   alles andere (Hüllkurven, Filter, LFOs, Effekte) in einer eigenen Ebene
//   IDEA:   Melodie- und Akkord-Generator mit Vorschau und MIDI-Export (eigene Ebene, Tastatur bleibt sichtbar)
// Alles ist in u (Einheiten) gesetzt und skaliert mit dem Fenster (festes Seitenverhältnis).
class AyjaxNightEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    static constexpr float baseW = 1100.f, baseH = 720.f;

    explicit AyjaxNightEditor (AyjaxNightProcessor&);
    ~AyjaxNightEditor() override;

    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;

    // für die Bildschirmfoto-Tests
    void setScaleForTests (float s) { setSize (juce::roundToInt (baseW * s), juce::roundToInt (baseH * s)); }
    void setEditOpenForTests (bool open, int tab = 0) { editTab = tab; setEditOpen (open); }
    void setBrowserOpenForTests (bool open) { setBrowserOpen (open); }
    void setIdeaOpenForTests (bool open) { setIdeaOpen (open); }
    ayx::gui::IdeaPanel& ideaPanelForTests() noexcept { return *ideaPanel; }
    void advanceAnimationForTests (int frames) { for (int i = 0; i < frames; ++i) timerCallback(); }
    juce::String layoutReportForTests() const;
    ayx::gui::XYPad& padForTests() noexcept { return *pad; }

private:
    using Knob = ayx::gui::Knob;
    using Chip = ayx::gui::Chip;
    using Fader = ayx::gui::Fader;

    void timerCallback() override;
    void paintPanels (juce::Graphics&);
    void setEditOpen (bool);
    void setBrowserOpen (bool);
    void setIdeaOpen (bool);
    void updateVisibility();
    Knob* addKnob (int paramIndex, int area, int tab = -1, int layer = -1, int engine = -1);
    Fader* addFader (int paramIndex, const juce::String& label, const juce::String& left, const juce::String& right, bool centre, int area, int tab = -1);
    ayx::gui::ChoiceBox* addChoice (int paramIndex, const juce::String& caption, int area, int tab = -1);
    Chip* addToggle (int paramIndex, const juce::String& text, int area, int tab = -1, int layer = -1);
    void addChoiceChips (int paramIndex, const juce::StringArray& labels, const juce::StringArray& tips, std::vector<Chip*>& out, int area);
    void showTextEntry (juce::Slider&, juce::RangedAudioParameter&);
    void showParamMenu (juce::Component& target, int param);
    void showPadMenu();
    void showHallTypes();
    void place (juce::Component*, float x, float y, float w, float h);

    AyjaxNightProcessor& proc;
    ayx::gui::NightLookAndFeel lnf;
    ayx::gui::NightBackground background;

    std::vector<std::unique_ptr<juce::Component>> owned;
    std::array<std::vector<juce::Component*>, ayx::params::Count> controlsFor {};     // Knob oder Fader je Parameter
    std::vector<std::unique_ptr<juce::ButtonParameterAttachment>> attachments;

    // Hauptseite
    std::array<ayx::gui::EngineCard*, 2> cards {};
    std::array<Chip*, 2> layerOn {};
    std::array<std::array<std::vector<Knob*>, 9>, 2> engineKnobs {};
    ayx::gui::XYPad* pad = nullptr;
    Fader *blendFader = nullptr, *gritFader = nullptr, *motionFader = nullptr;
    std::vector<Chip*> chordChips, atmosChips;

    // EDIT
    std::array<Chip*, 4> editTabs {};                                   // SOUND A, SOUND B, MOD, FX
    juce::TextButton hallType { "TYPE" };
    Chip editChip { "EDIT" }, ideaChip { "IDEA" };
    std::unique_ptr<ayx::gui::IdeaPanel> ideaPanel;

    ayx::gui::Icon prevBtn { ayx::gui::Icon::Kind::Prev }, nextBtn { ayx::gui::Icon::Kind::Next }, diceBtn { ayx::gui::Icon::Kind::Dice };
    juce::TextButton presetButton;
    ayx::gui::Meter meter;
    ayx::gui::NightKeyboard keyboard;
    ayx::gui::PresetBrowser browser;
    juce::TooltipWindow tooltips { this, 700 };

    std::unique_ptr<juce::TextEditor> entry;
    juce::RangedAudioParameter* entryParam = nullptr;

    bool editOpen = false, browserOpen = false, ideaOpen = false;
    int editTab = 0;
    float k = 1.f;
    std::array<int, 2> lastEngine { -1, -1 };
    std::array<bool, 2> lastOn { true, true };
    juce::String lastPresetKey;
    int lastScaleSig = -1, tableRefresh = 0, lastLearn = -2;
    std::array<bool, 128> lastDown {};
    ayx::MacroTable tableCache;

    struct Title { juce::Rectangle<float> r; juce::String text; int area; int tab; };
    std::vector<Title> titles;
    std::vector<juce::Rectangle<float>> glassMain, glassEdit, separators;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AyjaxNightEditor)
};
