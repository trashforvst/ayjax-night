#pragma once

#include <functional>
#include "PluginProcessor.h"
#include "Widgets.h"

// Preset-Browser: Kategorien links, Suche und Liste in der Mitte (Stern = Favorit), rechts Speichern/Umbenennen/Löschen
// und der Würfel (Zufalls-Preset) mit Sperren. Klick lädt (mit kurzem Aus-/Einblenden), Doppelklick lädt und schließt.
namespace ayx::gui
{
    class PresetBrowser : public juce::Component, private juce::ListBoxModel
    {
    public:
        explicit PresetBrowser (AyjaxNightProcessor&);
        ~PresetBrowser() override;

        void refresh();                         // Liste neu einlesen (nach Speichern usw.)
        void setScale (float k);
        void paint (juce::Graphics&) override;
        void resized() override;
        bool keyPressed (const juce::KeyPress&) override;

        std::function<void()> onClose;
        void randomPreset();
        // Würfel: eine neue Stelle im XY-Feld (MOOD × SPACE), nicht ganz am Rand (15 .. 85 %)
        static void rollPad (Preset& p, juce::Random& rng) noexcept;                    // Würfel (auch vom Kopf aus)
        int numShown() const noexcept { return shown.size(); }
        void selectCategoryForTests (int c) { setCategory (c); }
        void searchForTests (const juce::String& s) { searchField.setText (s, false); setCategory (category); }

    private:
        int getNumRows() override { return shown.size(); }
        void paintListBoxItem (int row, juce::Graphics&, int w, int h, bool selected) override;
        void listBoxItemClicked (int row, const juce::MouseEvent&) override;
        void listBoxItemDoubleClicked (int row, const juce::MouseEvent&) override;
        void selectedRowsChanged (int row) override;

        void setCategory (int c);
        void load (int row);
        void save();
        void renameSelected();
        void deleteSelected();
        void showMessage (const juce::String& m) { message = m; repaint(); }

        AyjaxNightProcessor& proc;
        juce::Array<PresetRef> all, shown;
        int category = 0;                       // 0 alle, 1 Favoriten, 2.. Kategorien, letzte = eigene
        float k = 1.f;
        juce::OwnedArray<Chip> catChips;
        juce::ListBox list;
        juce::TextEditor nameField, searchField;
        juce::TextButton saveCat, saveBtn { "SAVE" }, renameBtn { "RENAME" }, deleteBtn { "DELETE" }, closeBtn { "CLOSE" };
        Chip lockCat { "SAME CATEGORY" }, lockMacros { "KEEP MACROS" }, lockFx { "KEEP FX" };
        Icon dice { Icon::Kind::Dice };
        juce::String saveCategory { "Bells" }, message;
        juce::Rectangle<float> rightPanel;
        bool ignoreSelect = false;
    };
}
