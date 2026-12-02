#include "PresetBrowser.h"

namespace ayx::gui
{
    namespace
    {
        const juce::StringArray& catNames()
        {
            static const juce::StringArray c { "ALL", "FAVORITES", "KEYS", "PADS", "FORMANT", "TEXTURES", "BELLS", "PLUCKS", "AIR", "LAYERS", "LEADS", "FUTURE", "USER" };
            return c;
        }
    }

    PresetBrowser::PresetBrowser (AyjaxNightProcessor& p) : proc (p)
    {
        for (int i = 0; i < catNames().size(); ++i)
        {
            auto* c = catChips.add (new Chip (catNames()[i]));
            c->setClickingTogglesState (false);
            c->onClick = [this, i] { setCategory (i); };
            addAndMakeVisible (c);
        }
        searchField.setTextToShowWhenEmpty ("Search", juce::Colours::grey);
        searchField.onTextChange = [this] { setCategory (category); };
        searchField.onEscapeKey = [this] { searchField.clear(); setCategory (category); };
        searchField.setTooltip ("Type part of a name (or a category like keys, vox, rain ...).");
        addAndMakeVisible (searchField);
        list.setModel (this);
        list.setColour (juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
        list.setColour (juce::ListBox::outlineColourId, juce::Colours::transparentBlack);
        list.setOutlineThickness (0);
        addAndMakeVisible (list);

        nameField.setTextToShowWhenEmpty ("Preset name", juce::Colours::grey);
        nameField.setSelectAllWhenFocused (true);
        nameField.onReturnKey = [this] { save(); };
        addAndMakeVisible (nameField);

        saveCat.getProperties().set ("select", true);
        saveCat.onClick = [this]
        {
            juce::PopupMenu m;
            for (int i = 0; i < PresetLibrary::categories().size(); ++i) m.addItem (i + 1, PresetLibrary::categories()[i], true, PresetLibrary::categories()[i] == saveCategory);
            m.setLookAndFeel (&getLookAndFeel());
            juce::Component::SafePointer<PresetBrowser> sp (this);
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&saveCat), [sp] (int r)
            {
                if (sp == nullptr || r <= 0) return;
                sp->saveCategory = PresetLibrary::categories()[r - 1];
                sp->saveCat.setButtonText (sp->saveCategory.toUpperCase());
            });
        };
        for (auto* b : { &saveCat, &saveBtn, &renameBtn, &deleteBtn, &closeBtn }) addAndMakeVisible (b);
        saveBtn.onClick = [this] { save(); };
        renameBtn.onClick = [this] { renameSelected(); };
        deleteBtn.onClick = [this] { deleteSelected(); };
        closeBtn.onClick = [this] { if (onClose) onClose(); };
        closeBtn.getProperties().set ("ghost", true);

        for (auto* c : { &lockCat, &lockMacros, &lockFx }) { c->setClickingTogglesState (true); addAndMakeVisible (c); }
        lockCat.setTooltip ("Dice stays in the current category.");
        lockMacros.setTooltip ("Dice keeps your MOOD / SPACE / GRIT / MOTION settings.");
        lockFx.setTooltip ("Dice keeps your current effects (tape, wobble, chorus, delay, hall).");
        dice.setTooltip ("Random preset");
        dice.setFramed (true);
        dice.onClick = [this] { randomPreset(); };
        addAndMakeVisible (dice);
        setWantsKeyboardFocus (true);
        refresh();
    }

    PresetBrowser::~PresetBrowser() { list.setModel (nullptr); }

    void PresetBrowser::refresh()
    {
        all = PresetLibrary::all();
        saveCategory = proc.getPresetCategory().isNotEmpty() ? proc.getPresetCategory() : juce::String ("Bells");
        saveCat.setButtonText (saveCategory.toUpperCase());
        nameField.setText (proc.getPresetName(), false);
        setCategory (category);
    }

    void PresetBrowser::setCategory (int c)
    {
        category = juce::jlimit (0, catNames().size() - 1, c);
        for (int i = 0; i < catChips.size(); ++i) catChips[i]->setToggleState (i == category, juce::dontSendNotification);
        shown.clear();
        for (const auto& r : all)
        {
            bool ok = true;
            if (category == 1) ok = PresetLibrary::isFavorite (r.key());
            else if (category == catNames().size() - 1) ok = ! r.factory;
            else if (category >= 2) ok = r.category == PresetLibrary::categories()[category - 2];
            const auto q = searchField.getText().trim();
            if (ok && q.isNotEmpty())
            {
                // jedes Wort muss im Namen oder in der Kategorie vorkommen
                juce::StringArray words;
                words.addTokens (q, " ", "");
                words.removeEmptyStrings();
                for (const auto& w : words) ok = ok && (r.name.containsIgnoreCase (w) || r.category.containsIgnoreCase (w));
            }
            if (ok) shown.add (r);
        }
        list.updateContent();
        ignoreSelect = true;
        list.deselectAllRows();
        for (int i = 0; i < shown.size(); ++i)
            if (shown.getReference (i).key() == proc.getPresetKey()) { list.selectRow (i); break; }
        ignoreSelect = false;
        repaint();
    }

    void PresetBrowser::setScale (float s)
    {
        k = s;
        list.setRowHeight (juce::roundToInt (28.f * k));
        resized();
    }

    void PresetBrowser::paint (juce::Graphics& g)
    {
        const auto& t = dynamic_cast<AyLookAndFeel&> (getLookAndFeel()).tk();
        ui::drawGlass (g, getLocalBounds().toFloat(), ui::radiusPanel * k, t, k, true);
        drawCaps (g, "PRESETS", { 20.f * k, 12.f * k, 200.f * k, 16.f * k }, 10.5f * k, t.textLo, juce::Justification::centredLeft, ui::SemiBold);
        drawCaps (g, "SAVE AS", { rightPanel.getX(), 12.f * k, 200.f * k, 16.f * k }, 10.5f * k, t.textLo, juce::Justification::centredLeft, ui::SemiBold);
        drawCaps (g, "DICE", { rightPanel.getX(), rightPanel.getY() + 150.f * k, 200.f * k, 16.f * k }, 10.5f * k, t.textLo, juce::Justification::centredLeft, ui::SemiBold);
        ui::drawVSeparator (g, rightPanel.getX() - 14.f * k, 16.f * k, static_cast<float> (getHeight()) - 16.f * k, t, k);
        if (message.isNotEmpty())
        {
            g.setFont (ui::font (11.5f * k));
            g.setColour (t.accentText);
            g.drawFittedText (message, juce::Rectangle<float> (rightPanel.getX(), static_cast<float> (getHeight()) - 44.f * k, rightPanel.getWidth(), 30.f * k).toNearestInt(),
                              juce::Justification::centredLeft, 2);
        }
        if (shown.isEmpty())
        {
            g.setFont (ui::font (12.f * k));
            g.setColour (t.textLo);
            g.drawText (category == 1 ? "No favorites yet - click a star." : "No presets here yet.", list.getBounds().toFloat(), juce::Justification::centred, false);
        }
    }

    void PresetBrowser::resized()
    {
        const float W = static_cast<float> (getWidth()), H = static_cast<float> (getHeight());
        auto R = [this] (float x, float y, float w, float h) { return juce::Rectangle<float> (x, y, w, h).toNearestInt(); };
        juce::ignoreUnused (R);
        float y = 36.f * k;
        for (auto* c : catChips) { c->setBounds (juce::Rectangle<float> (16.f * k, y, 120.f * k, 24.f * k).toNearestInt()); y += 28.f * k; }
        rightPanel = { W - 276.f * k, 36.f * k, 256.f * k, H - 48.f * k };
        searchField.setBounds (juce::Rectangle<float> (150.f * k, 36.f * k, rightPanel.getX() - 178.f * k, 26.f * k).toNearestInt());
        ui::styleField (searchField, dynamic_cast<AyLookAndFeel&> (getLookAndFeel()).tk(), k, "Search");
        list.setBounds (juce::Rectangle<float> (150.f * k, 68.f * k, rightPanel.getX() - 178.f * k, H - 82.f * k).toNearestInt());
        const float rx = rightPanel.getX(), rw = rightPanel.getWidth();
        nameField.setBounds (juce::Rectangle<float> (rx, 36.f * k, rw, 26.f * k).toNearestInt());
        ui::styleField (nameField, dynamic_cast<AyLookAndFeel&> (getLookAndFeel()).tk(), k, "Preset name");
        saveCat.setBounds (juce::Rectangle<float> (rx, 68.f * k, rw * 0.62f, 24.f * k).toNearestInt());
        saveBtn.setBounds (juce::Rectangle<float> (rx + rw * 0.65f, 68.f * k, rw * 0.35f, 24.f * k).toNearestInt());
        renameBtn.setBounds (juce::Rectangle<float> (rx, 102.f * k, rw * 0.48f, 24.f * k).toNearestInt());
        deleteBtn.setBounds (juce::Rectangle<float> (rx + rw * 0.52f, 102.f * k, rw * 0.48f, 24.f * k).toNearestInt());
        const float dy = rightPanel.getY() + 172.f * k;
        dice.setBounds (juce::Rectangle<float> (rx, dy, 34.f * k, 34.f * k).toNearestInt());
        lockCat.setBounds (juce::Rectangle<float> (rx + 44.f * k, dy, rw - 44.f * k, 22.f * k).toNearestInt());
        lockMacros.setBounds (juce::Rectangle<float> (rx + 44.f * k, dy + 26.f * k, rw - 44.f * k, 22.f * k).toNearestInt());
        lockFx.setBounds (juce::Rectangle<float> (rx + 44.f * k, dy + 52.f * k, rw - 44.f * k, 22.f * k).toNearestInt());
        closeBtn.setBounds (juce::Rectangle<float> (W - 96.f * k, 8.f * k, 80.f * k, 22.f * k).toNearestInt());
    }

    void PresetBrowser::paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected)
    {
        if (! juce::isPositiveAndBelow (row, shown.size())) return;
        const auto& t = dynamic_cast<AyLookAndFeel&> (getLookAndFeel()).tk();
        const auto& r = shown.getReference (row);
        auto b = juce::Rectangle<float> (0.f, 0.f, static_cast<float> (w), static_cast<float> (h)).reduced (2.f * k, 1.f * k);
        if (selected)
        {
            g.setColour (t.accentFill.withMultipliedAlpha (1.5f));
            g.fillRoundedRectangle (b, 6.f * k);
        }
        const bool fav = PresetLibrary::isFavorite (r.key());
        // Stern
        {
            juce::Path star;
            const auto c = juce::Point<float> (b.getRight() - 16.f * k, b.getCentreY());
            star.addStar (c, 5, 3.f * k, 7.f * k, 0.f);
            g.setColour (fav ? t.accent : t.iconLo);
            if (fav) g.fillPath (star);
            else g.strokePath (star, juce::PathStrokeType (std::max (1.f, 1.1f * k)));
        }
        g.setFont (ui::font (12.5f * k, selected ? ui::SemiBold : ui::Medium));
        g.setColour (selected ? t.textHi : t.text);
        g.drawText (r.name, b.withTrimmedLeft (10.f * k).withTrimmedRight (120.f * k), juce::Justification::centredLeft, true);
        drawCaps (g, (r.factory ? r.category : r.category + "  USER").toUpperCase(), b.withTrimmedRight (34.f * k).withLeft (b.getRight() - 140.f * k), 9.f * k, t.textLo,
                  juce::Justification::centredRight, ui::Medium);
    }

    void PresetBrowser::listBoxItemClicked (int row, const juce::MouseEvent& e)
    {
        if (! juce::isPositiveAndBelow (row, shown.size())) return;
        if (e.x > list.getWidth() - juce::roundToInt (36.f * k))
        {
            const auto key = shown.getReference (row).key();
            PresetLibrary::setFavorite (key, ! PresetLibrary::isFavorite (key));
            if (category == 1) setCategory (1);
            list.repaintRow (row);
        }
    }

    void PresetBrowser::listBoxItemDoubleClicked (int row, const juce::MouseEvent&)
    {
        load (row);
        if (onClose) onClose();
    }

    void PresetBrowser::selectedRowsChanged (int row)
    {
        if (! ignoreSelect && row >= 0) load (row);
    }

    void PresetBrowser::load (int row)
    {
        if (! juce::isPositiveAndBelow (row, shown.size())) return;
        Preset p;
        const auto& r = shown.getReference (row);
        if (PresetLibrary::load (r, p))
        {
            proc.requestPreset (p, r.key());
            nameField.setText (r.name, false);
            saveCategory = r.category;
            saveCat.setButtonText (saveCategory.toUpperCase());
            showMessage ({});
        }
        else showMessage ("Could not read this preset.");
    }

    void PresetBrowser::save()
    {
        auto p = proc.capturePreset (nameField.getText().trim(), saveCategory);
        juce::File written;
        auto err = PresetLibrary::save (p, false, &written);
        if (err == "exists")
        {
            // gleicher Name: überschreiben (das ist das eigene Preset)
            err = PresetLibrary::save (p, true, &written);
        }
        if (err.isNotEmpty()) { showMessage (err); return; }
        proc.setPresetIdentity (PresetLibrary::sanitise (p.name), saveCategory, "user:" + written.getFullPathName());
        showMessage ("Saved.");
        all = PresetLibrary::all();
        setCategory (category);
    }

    void PresetBrowser::renameSelected()
    {
        const int row = list.getSelectedRow();
        if (! juce::isPositiveAndBelow (row, shown.size())) { showMessage ("Select one of your presets first."); return; }
        const auto r = shown.getReference (row);
        const auto err = PresetLibrary::rename (r, nameField.getText());
        if (err.isNotEmpty()) { showMessage (err); return; }
        const auto newName = PresetLibrary::sanitise (nameField.getText());
        if (r.key() == proc.getPresetKey()) proc.setPresetIdentity (newName, r.category, "user:" + r.file.getSiblingFile (newName + ".json").getFullPathName());
        showMessage ("Renamed.");
        all = PresetLibrary::all();
        setCategory (category);
    }

    void PresetBrowser::deleteSelected()
    {
        const int row = list.getSelectedRow();
        if (! juce::isPositiveAndBelow (row, shown.size())) { showMessage ("Select one of your presets first."); return; }
        const auto err = PresetLibrary::remove (shown.getReference (row));
        if (err.isNotEmpty()) { showMessage (err); return; }
        showMessage ("Deleted.");
        all = PresetLibrary::all();
        setCategory (category);
    }

    void PresetBrowser::randomPreset()
    {
        if (all.isEmpty()) all = PresetLibrary::all();
        juce::Array<PresetRef> pool;
        for (const auto& r : all)
            if (r.key() != proc.getPresetKey() && (! lockCat.getToggleState() || r.category == proc.getPresetCategory()))
                pool.add (r);
        if (pool.isEmpty()) return;
        const auto& pick = pool.getReference (juce::Random::getSystemRandom().nextInt (pool.size()));
        Preset p;
        if (! PresetLibrary::load (pick, p)) return;
        // Sperren: aktuelle Makro-Stellungen bzw. Effekte behalten - sonst würfelt der Würfel auch das XY-Feld
        if (lockMacros.getToggleState())
            for (int m = params::Mood; m <= params::Motion; ++m) p.values[static_cast<size_t> (m)] = proc.getParamReal (m);
        else
            rollPad (p, juce::Random::getSystemRandom());
        if (lockFx.getToggleState())
        {
            for (int i = params::TapeOn; i <= params::Width; ++i) p.values[static_cast<size_t> (i)] = proc.getParamReal (i);
            // die Makro-Einträge auf Effekte aus der aktuellen Tabelle übernehmen
            const auto cur = proc.getMacroTable();
            for (int i = p.macros.count; --i >= 0;)
                if (p.macros.entries[static_cast<size_t> (i)].target >= params::TapeOn && p.macros.entries[static_cast<size_t> (i)].target <= params::Width)
                    p.macros.set (p.macros.entries[static_cast<size_t> (i)].macro, p.macros.entries[static_cast<size_t> (i)].target, 0.f);
            for (int i = 0; i < cur.count; ++i)
                if (cur.entries[static_cast<size_t> (i)].target >= params::TapeOn && cur.entries[static_cast<size_t> (i)].target <= params::Width)
                    p.macros.set (cur.entries[static_cast<size_t> (i)].macro, cur.entries[static_cast<size_t> (i)].target, cur.entries[static_cast<size_t> (i)].depth, cur.entries[static_cast<size_t> (i)].curve);
        }
        proc.requestPreset (p, pick.key());
        nameField.setText (pick.name, false);
        setCategory (category);
    }

    void PresetBrowser::rollPad (Preset& p, juce::Random& rng) noexcept
    {
        p.values[static_cast<size_t> (params::Mood)]  = 15.f + 70.f * rng.nextFloat();
        p.values[static_cast<size_t> (params::Space)] = 15.f + 70.f * rng.nextFloat();
    }

    bool PresetBrowser::keyPressed (const juce::KeyPress& key)
    {
        if (key == juce::KeyPress::escapeKey) { if (onClose) onClose(); return true; }
        return false;
    }
}
