#pragma once

#include <array>
#include <functional>
#include <memory>
#include <vector>
#include "../PluginProcessor.h"
#include "../ui/Widgets.h"

// IDEA – der Bereich in der Oberfläche (ein- und ausklappbar über IDEA im Kopf).
//
//   links:  KEY, SCALE, STYLE, MOOD, LENGTH, DENSITY, HUMANIZE, LOOP, Vorschau (Tempo im Standalone, Lautstärke)
//   oben:   NEW IDEA, je Bereich "neu" (CHORDS, MELODY, RHYTHM, BASS) mit Schloss, PLAY
//   Zeile:  Verlauf (zurück / Liste / vor), Favorit, Seed zum Eintippen und Kopieren, DRAG MIDI, SAVE
//   Mitte:  Mini-Piano-Roll: Akkordnamen, Spuren Chords / Melody / Bass in eigenen Farben, Abspielmarke.
//           Je Spur: stumm, Klang der Vorschau, Oktave, Transponieren. Eine Spur in den DAW ziehen = nur diese Spur.
// Alles in u (Einheiten) gesetzt; der Editor gibt den Maßstab k vor.
namespace ayx::gui
{
    class IdeaPanel final : public juce::Component
    {
    public:
        static constexpr float baseW = 1052.f, baseH = 488.f;

        explicit IdeaPanel (AyjaxNightProcessor&);
        ~IdeaPanel() override;

        void setScale (float k);
        void tick();                                      // vom Editor (30 Hz): Abspielmarke, Zustände
        void refresh();                                   // alles neu aus der Sitzung lesen

        void paint (juce::Graphics&) override;
        void resized() override;

        juce::String layoutReport() const;                // Tests: überlappt etwas, ragt etwas hinaus, passt jeder Text?

        // Tests: Bedienung wie mit der Maus
        void clickNewIdeaForTests();
        void clickRenewForTests (int part);
        juce::String seedTextForTests() const;

        // gemeinsame Hilfen der Unter-Bausteine
        struct LaneData
        {
            std::vector<ayx::idea::Note> notes;
            juce::Colour colour;
            bool muted = false;
            int lo = 48, hi = 72;                         // gezeigter Tonbereich
        };
        struct ChordLabel { int start = 0, length = 0; juce::String text; };
        static juce::Colour trackColour (int track);

    private:
        class MiniFader;
        class PickBox;
        class Stepper;
        class StarButton;
        class DragHandle;
        class Roll;

        using Session = ayx::idea::IdeaSession;
        void change (const std::function<void (Session&)>&, bool pattern = true, bool sounds = false);
        void applySettings (const std::function<void (ayx::idea::Settings&)>&);
        void place (juce::Component&, float x, float y, float w, float h);
        void showKeyMenu();
        void showScaleMenu();
        void showSoundMenu (int track);
        void showHistoryMenu();
        void saveMidi();
        void commitSeed();
        void resetSeed();
        juce::File writeDrag (int trackMask);
        bool writeFile (const juce::File&);
        template <typename T> T* make (T* c);

        AyjaxNightProcessor& proc;
        float k = 1.f;

        std::vector<std::unique_ptr<juce::Component>> owned;
        PickBox *keyBox = nullptr, *scaleBox = nullptr, *historyBox = nullptr;
        std::vector<Chip*> styleChips, moodChips, barChips;
        MiniFader *density = nullptr, *level = nullptr;
        Stepper* bpm = nullptr;
        Chip *humanizeChip = nullptr, *loopChip = nullptr, *copyChip = nullptr, *saveChip = nullptr;
        juce::Button *newButton = nullptr, *playButton = nullptr;
        std::array<juce::Button*, 4> partButtons {};
        std::array<Icon*, 4> lockIcons {};
        Icon *prevIcon = nullptr, *nextIcon = nullptr;
        StarButton* star = nullptr;
        DragHandle* dragAll = nullptr;
        juce::TextEditor seed;
        Roll* roll = nullptr;
        std::array<Chip*, 3> muteChips {};
        std::array<PickBox*, 3> soundBoxes {};
        std::array<Stepper*, 3> octSteppers {}, trSteppers {};

        // aus der Sitzung gelesen (für Zeichnen ohne Sperre)
        std::array<LaneData, 3> lanes;
        std::vector<ChordLabel> chordLabels;
        int totalTicks = 4 * 384;
        juce::String info1, info2, keyText, tempoText;
        juce::uint32 seenSerial = 0;
        bool seedBad = false;

        std::unique_ptr<juce::FileChooser> chooser;
        friend class Roll;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (IdeaPanel)
    };
}
