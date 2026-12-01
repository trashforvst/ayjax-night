#pragma once

#include <array>
#include <memory>
#include <vector>
#include "PluginProcessor.h"
#include "ui/Widgets.h"
#include "ui/Keyboard.h"
#include "ui/NightBackground.h"
#include "ui/IdeaView.h"
#include "ui/PresetBrowser.h"

// Oberfläche von AYJAX NIGHT.
//   Kopf: Wortmarke, Preset (Pfeile, Name -> Browser, Würfel), DETAIL, Pegel
//   links: vier große Makros, darunter Layer A/B (Engine + Regler) und OUT
//   rechts: IDEA (Melodie-Generator, Vorspielen, Drag & Drop) und PLAY (Scale Lock, Akkord, Strum, Humanize)
//   unten: Tastatur (Skala hervorgehoben)
//   DETAIL (über den Makros): MOD (LFOs, Drift, Filter-Hüllkurve, Spielhilfen), FX (alle Effekte)
// Alles ist in u (Einheiten) gesetzt und skaliert mit dem Fenster (festes Seitenverhältnis).
class AyjaxNightEditor final : public juce::AudioProcessorEditor, public juce::DragAndDropContainer, private juce::Timer
{
public:
    static constexpr float baseW = 1100.f, baseH = 720.f;

    explicit AyjaxNightEditor (AyjaxNightProcessor&);
    ~AyjaxNightEditor() override;

    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;

    // für die Bildschirmfoto-Tests
    void setScaleForTests (float s) { setSize (juce::roundToInt (baseW * s), juce::roundToInt (baseH * s)); }
    void setDetailOpenForTests (bool open, int tab = 0) { detailTab = tab; setDetailOpen (open); }
    void setBrowserOpenForTests (bool open) { setBrowserOpen (open); }
    void setLayerForTests (int layer) { selectLayer (layer); }
    void advanceAnimationForTests (int frames) { for (int i = 0; i < frames; ++i) timerCallback(); }
    juce::String layoutReportForTests() const;

private:
    using Knob = ayx::gui::Knob;
    using Chip = ayx::gui::Chip;

    void timerCallback() override;
    void paintPanels (juce::Graphics&);
    void setDetailOpen (bool);
    void setBrowserOpen (bool);
    void selectLayer (int);
    void updateVisibility();
    Knob* addKnob (int paramIndex, Knob::Style = Knob::Style::Small);
    ayx::gui::ChoiceBox* addChoice (int paramIndex, const juce::String& caption);
    Chip* addToggle (int paramIndex, const juce::String& text);
    void addChoiceChips (int paramIndex, const juce::StringArray& labels, std::vector<Chip*>& out);
    void showTextEntry (Knob&);
    void showKnobMenu (Knob&);
    void showHallTypes();
    void place (juce::Component*, float x, float y, float w, float h);
    void dragIdea();
    void saveIdea();

    AyjaxNightProcessor& proc;
    ayx::gui::NightLookAndFeel lnf;
    ayx::gui::NightBackground background;

    std::vector<std::unique_ptr<juce::Component>> owned;
    std::array<std::vector<Knob*>, ayx::params::Count> knobsFor {};
    std::array<Knob*, 4> macroKnobs {};
    std::vector<std::unique_ptr<juce::ButtonParameterAttachment>> attachments;

    // Layer-Leiste: pro Layer Engine-Regler (je Engine) und Layer-Regler
    std::array<std::array<std::vector<Knob*>, 4>, 2> engineKnobs {};
    std::array<std::vector<Knob*>, 2> layerKnobs {};
    std::array<Chip*, 2> layerTabs {}, layerOn {};
    std::array<Chip*, 4> engineChips {};
    Knob* outKnob = nullptr;

    // IDEA und PLAY
    std::vector<Chip*> styleChips, barChips, densityChips;
    Chip *ideaPlay = nullptr, *ideaNew = nullptr, *lockRhythm = nullptr, *lockNotes = nullptr, *scaleChip = nullptr;
    juce::TextButton dragBtn { "DRAG MIDI" }, saveMidiBtn { "SAVE MIDI" };
    ayx::gui::IdeaView ideaView;
    std::unique_ptr<juce::FileChooser> chooser;

    // DETAIL
    std::array<Chip*, 2> detailTabs {};                                    // MOD, FX
    juce::TextButton hallType { "TYPE" };

    Chip detailChip { "DETAIL" };
    ayx::gui::Icon prevBtn { ayx::gui::Icon::Kind::Prev }, nextBtn { ayx::gui::Icon::Kind::Next }, diceBtn { ayx::gui::Icon::Kind::Dice };
    juce::TextButton presetButton;
    ayx::gui::Meter meter;
    ayx::gui::NightKeyboard keyboard;
    ayx::gui::PresetBrowser browser;
    juce::TooltipWindow tooltips { this, 700 };

    std::unique_ptr<juce::TextEditor> entry;
    Knob* entryKnob = nullptr;

    bool detailOpen = false, browserOpen = false;
    int detailTab = 0, selLayer = 0;
    float k = 1.f;
    std::array<int, 2> lastEngine { -1, -1 };
    juce::String lastPresetKey;
    int lastScaleSig = -1, tableRefresh = 0, lastLearn = -2;
    std::array<bool, 128> lastDown {};
    ayx::MacroTable tableCache;

    struct Title { juce::Rectangle<float> r; juce::String text; int tab; };   // tab: -1 immer, 0/1 DETAIL-Seite, 9 immer
    std::vector<Title> titles;
    std::vector<juce::Rectangle<float>> glassAlways, glassMain, separators;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AyjaxNightEditor)
};
