#include "PluginEditor.h"
#include "music/Scales.h"

using namespace ayx;
using namespace ayx::params;
using ayx::gui::Knob;
using ayx::gui::Chip;
using ayx::gui::Fader;

namespace
{
    // AYJAX NIGHT: fast schwarz, Rauchgrau, Violett und Eisblau
    const ui::Palette nightPalette { juce::Colour (0xff07080c), juce::Colour (0xff8d91a2), juce::Colour (0xff9b8cff), juce::Colour (0xff6fd3ff), false };

    // Bereiche: Hauptseite, EDIT-Ebene, immer (Kopf)
    enum Area { AreaMain = 1, AreaEdit = 2 };
    enum EditTab { TabSoundA = 0, TabSoundB = 1, TabMod = 2, TabFx = 3 };

    void tag (juce::Component& c, int area, int tab = -1, int layer = -1, int engine = -1)
    {
        c.getProperties().set ("area", area);
        c.getProperties().set ("tab", tab);
        c.getProperties().set ("layer", layer);
        c.getProperties().set ("engine", engine);
    }

    // die drei Regler jeder Engine auf ihrer Karte
    const std::array<int, 3>& engineParams (int engine)
    {
        static const std::array<int, 3> sets[9] = {
            { ABellBright, ABellDecay, ABellInharm },
            { APluckDamp, APluckPick, APluckDecay },
            { APadMorph, APadUnison, AAttack },
            { AAirVowel, AAirBreath, AAirVibrato },
            { AKeysTone, AKeysDecay, AKeysWarm },
            { AVoxVowel, AVoxFormant, AVoxMove },
            { AGrainDensity, AGrainSize, AGrainSpread },
            { ATineTone, ATineBark, ATineDecay },
            { ABodyKind, ABodyTone, ABodyLife } };
        return sets[std::clamp (engine, 0, 8)];
    }

    const juce::StringArray chordShort { "OFF", "MIN", "MIN7", "MIN9", "ADD9", "SUS2", "SUS4", "POWER", "OCT", "MAJ", "MAJ7", "TRIAD", "7TH" };
}

AyjaxNightEditor::AyjaxNightEditor (AyjaxNightProcessor& p)
    : AudioProcessorEditor (p), proc (p), keyboard (p.keyboardState), browser (p)
{
    lnf.setPalette (nightPalette);
    setLookAndFeel (&lnf);
    tooltips.setLookAndFeel (&lnf);

    background.setPalette (nightPalette);
    background.paintPanels = [this] (juce::Graphics& g) { paintPanels (g); };
    addAndMakeVisible (background);

    //==========================================================================
    // SOUND A / B: Karte (Hintergrund), ON, drei Regler je Engine
    for (int L = 0; L < 2; ++L)
    {
        auto* card = new ayx::gui::EngineCard (L, *proc.apvts.getParameter (def (lp (L, AEngine)).id));
        owned.emplace_back (card);
        card->getProperties().set ("backdrop", true);
        addAndMakeVisible (card);
        tag (*card, AreaMain);
        cards[static_cast<size_t> (L)] = card;
        card->currentSource = [this] (int layer) { return proc.getLayerSourceIndex (layer); };
        card->onPickSource = [this] (int layer, int index) { proc.applySource (layer, index); };
        card->setTooltip ("Pick the sound: arrows step through all sounds, click the name for the list.");

        auto* on = addToggle (lp (L, AOn), "ON", AreaMain);
        on->setTooltip (L == 0 ? "Switch sound A on or off." : "Switch sound B on or off. Each note plays both sounds - BLEND mixes them.");
        layerOn[static_cast<size_t> (L)] = on;

        for (int e = 0; e < static_cast<int> (EngineType::NumTypes); ++e)
            for (int pa : engineParams (e))
                engineKnobs[static_cast<size_t> (L)][static_cast<size_t> (e)].push_back (addKnob (lp (L, pa), AreaMain, -1, L, e));
    }

    //==========================================================================
    // XY-Feld und Schieber
    pad = new ayx::gui::XYPad (*proc.apvts.getParameter (def (Mood).id), *proc.apvts.getParameter (def (Space).id));
    owned.emplace_back (pad);
    pad->setLabels ("DARK", "BRIGHT", "DRY", "HUGE");
    pad->setTooltip ("Drag the dot. Left/right: dark to bright (MOOD). Down/up: dry to huge (SPACE).\n"
                     "Double-click: back to the preset as it was made. Right-click: MIDI Learn.");
    pad->onContextMenu = [this] { showPadMenu(); };
    addAndMakeVisible (pad);
    tag (*pad, AreaMain);

    blendFader  = addFader (Blend, "BLEND", "ONLY A", "ONLY B", true, AreaMain);
    gritFader   = addFader (Grit, "GRIT", "CLEAN", "BROKEN", false, AreaMain);
    motionFader = addFader (Motion, "MOTION", "STILL", "ALIVE", false, AreaMain);

    //==========================================================================
    // CHORDS
    tag (*addToggle (ScaleOn, "SCALE", AreaMain), AreaMain);
    addChoice (ScaleRoot, "KEY", AreaMain);
    tag (*addToggle (ArpOn, "ARP", AreaMain), AreaMain);
    addChoice (ArpDiv, "", AreaMain);
    addChoice (ScaleType, "", AreaMain);
    addChoiceChips (ChordType, chordShort, chordNames(), chordChips, AreaMain);
    addFader (Strum, "STRUM", "TOGETHER", "ONE BY ONE", false, AreaMain);
    addFader (Humanize, "HUMAN", "TIGHT", "LOOSE", false, AreaMain);

    // ATMOS + OUTPUT
    addChoiceChips (AtmosType, atmosNames(), { "No noise layer.", "Vinyl crackle, soft hiss and rumble.", "Rain drops on a soft rain bed.",
                                               "Gusty wind, different left and right.", "Tape hiss with a slight flutter.", "Radio static with dropouts." },
                    atmosChips, AreaMain);
    addFader (AtmosLevel, "LEVEL", "QUIET", "LOUD", false, AreaMain);
    addFader (Out, "OUTPUT", "", "", false, AreaMain);

    //==========================================================================
    // EDIT: SOUND A / SOUND B
    for (int L = 0; L < 2; ++L)
        for (int pa : { ALevel, AOctave, ADetune, APan, ACutoff, AReso, AFenvAmt, AKeytrack,
                        AAttack, ADecay, ASustain, ARelease, AFAttack, AFDecay, AFSustain, AFRelease, APitchEnv, APitchTime, ALowCut, AClick })
            addKnob (lp (L, pa), AreaEdit, L == 0 ? TabSoundA : TabSoundB);
    // EDIT: MOD
    for (int i : { L1Rate, L1Depth, L2Rate, L2Depth, DriftRate, DriftPitch, DriftCutoff, DriftPan, Glide, VelSens, BendRange, Tune, Width, Bpm, ArpOct, ArpGate, VibDepth, VibRate })
        addKnob (i, AreaEdit, TabMod);
    addChoice (ArpMode, "", AreaEdit, TabMod);
    addKnob (PumpAmount, AreaEdit, TabFx);
    addChoice (PumpDiv, "", AreaEdit, TabFx);
    for (int i : { L1Shape, L2Shape, L1Div, L2Div }) addChoice (i, "", AreaEdit, TabMod);
    for (int i : { L1Sync, L2Sync }) addToggle (i, "SYNC", AreaEdit, TabMod);
    addToggle (PolyMode, "MONO", AreaEdit, TabMod);
    addToggle (Legato, "LEGATO", AreaEdit, TabMod);
    // EDIT: FX
    for (int i : { TapeDrive, TapeCrush, TapeNoise, TapeTone, WobDepth, WobRate, ChoMix, ChoRate, ChoDepth, DlyMix, DlyTime, DlyFeedback, DlyTone,
                   RevMix, RevSize, RevDecay, RevPredelay, RevDamp, ShimMix, RvsMix, RvsLen, WarpAmount, WarpRate, WarpMix })
        addKnob (i, AreaEdit, TabFx);
    addChoice (WarpType, "", AreaEdit, TabFx);
    addChoice (WarpDiv, "", AreaEdit, TabFx);
    addToggle (WarpSync, "SYNC", AreaEdit, TabFx);
    for (int i : { TapeOn, WobOn, ChoOn, DlyOn, RevOn }) addToggle (i, "ON", AreaEdit, TabFx);
    addToggle (DlySync, "SYNC", AreaEdit, TabFx);
    addChoice (DlyDiv, "", AreaEdit, TabFx);
    hallType.getProperties().set ("select", true);
    hallType.setTooltip ("Hall presets: from a small room to a cathedral.");
    hallType.onClick = [this] { showHallTypes(); };
    addAndMakeVisible (hallType);
    tag (hallType, AreaEdit, TabFx);

    static const char* tabNames[4] = { "SOUND A", "SOUND B", "MOD", "FX" };
    static const char* tabTips[4] = { "Level, tuning, envelopes and filter of sound A.", "Level, tuning, envelopes and filter of sound B.",
                                      "LFOs, drift and how notes are played.", "Tape, wobble, chorus, warp, delay and hall." };
    for (int t = 0; t < 4; ++t)
    {
        auto* c = new Chip (tabNames[t]);
        owned.emplace_back (c);
        c->setClickingTogglesState (false);
        c->setTooltip (tabTips[t]);
        c->onClick = [this, t] { editTab = t; setEditOpen (true); };
        addAndMakeVisible (c);
        editTabs[static_cast<size_t> (t)] = c;
    }

    //==========================================================================
    // Kopf
    addAndMakeVisible (editChip);
    editChip.setClickingTogglesState (false);
    editChip.setTooltip ("All the details: envelopes, filter, LFOs and effects.");
    editChip.onClick = [this] { setEditOpen (! editOpen); };
    addAndMakeVisible (ideaChip);
    ideaChip.setClickingTogglesState (false);
    ideaChip.setTooltip ("IDEA: chords, melody and bass at the push of a button - play them, then drag the MIDI into your DAW.");
    ideaChip.onClick = [this] { setIdeaOpen (! ideaOpen); };
    ideaPanel = std::make_unique<ayx::gui::IdeaPanel> (p);
    addChildComponent (*ideaPanel);
    {
        const juce::ScopedLock sl (p.ideaLock());
        ideaOpen = p.ideaSession().panelOpen;
    }
    ideaChip.setToggleState (ideaOpen, juce::dontSendNotification);
    for (auto* b : { &prevBtn, &nextBtn, &diceBtn }) addAndMakeVisible (b);
    prevBtn.setTooltip ("Previous preset (left arrow key)");
    nextBtn.setTooltip ("Next preset (right arrow key)");
    diceBtn.setTooltip ("Random preset at a random spot on the MOOD / SPACE pad.");
    prevBtn.onClick = [this] { proc.stepPreset (-1); };
    nextBtn.onClick = [this] { proc.stepPreset (1); };
    diceBtn.onClick = [this] { browser.randomPreset(); };
    presetButton.getProperties().set ("ghost", true);
    presetButton.setTooltip ("Open the preset browser (search, favorites, save)");
    presetButton.onClick = [this] { setBrowserOpen (! browserOpen); };
    addAndMakeVisible (presetButton);
    addAndMakeVisible (meter);
    meter.setTooltip ("Output level");

    keyboard.scaleMark = [this] (int note)
    {
        if (proc.getParamReal (ScaleOn) < 0.5f) return 0;
        const int root = juce::roundToInt (proc.getParamReal (ScaleRoot)), type = juce::roundToInt (proc.getParamReal (ScaleType));
        if (! music::inScale (note, root, type)) return 0;
        return music::mod12 (note - root) == 0 ? 2 : 1;
    };
    addAndMakeVisible (keyboard);

    browser.onClose = [this] { setBrowserOpen (false); };
    addChildComponent (browser);

    setResizable (true, true);
    if (auto* c = getConstrainer())
    {
        c->setFixedAspectRatio (static_cast<double> (baseW / baseH));
        c->setSizeLimits (juce::roundToInt (baseW * 0.7f), juce::roundToInt (baseH * 0.7f), juce::roundToInt (baseW * 2.f), juce::roundToInt (baseH * 2.f));
    }
    setSize (juce::roundToInt (baseW), juce::roundToInt (baseH));
    setWantsKeyboardFocus (true);
    timerCallback();
    startTimerHz (30);
}

AyjaxNightEditor::~AyjaxNightEditor()
{
    stopTimer();
    attachments.clear();
    tooltips.setLookAndFeel (nullptr);
    setLookAndFeel (nullptr);
}

//==============================================================================
Knob* AyjaxNightEditor::addKnob (int index, int area, int tab, int layer, int engine)
{
    auto* prm = proc.apvts.getParameter (def (index).id);
    jassert (prm != nullptr);
    auto* kb = new Knob (*prm, Knob::Style::Small);
    owned.emplace_back (kb);
    kb->setLabel (def (index).label);
    kb->setTooltip (def (index).tip + juce::String ("\nDouble-click: type a value. Right-click: reset or MIDI Learn."));
    kb->onTextEntryRequest = [this] (Knob& k2) { showTextEntry (k2, k2.parameter()); };
    kb->onContextMenu = [this, index] (Knob& k2) { showParamMenu (k2, index); };
    kb->getProperties().set ("param", index);
    tag (*kb, area, tab, layer, engine);
    addAndMakeVisible (kb);
    kb->setBufferedToImage (true);
    controlsFor[static_cast<size_t> (index)].push_back (kb);
    return kb;
}

Fader* AyjaxNightEditor::addFader (int index, const juce::String& label, const juce::String& left, const juce::String& right, bool centre, int area, int tab)
{
    auto* f = new Fader (*proc.apvts.getParameter (def (index).id), label, left, right, centre);
    owned.emplace_back (f);
    f->setTooltip (def (index).tip + juce::String ("\nDouble-click: type a value. Right-click: reset or MIDI Learn."));
    f->onTextEntryRequest = [this] (Fader& f2) { showTextEntry (f2, f2.parameter()); };
    f->onContextMenu = [this, index] (Fader& f2) { showParamMenu (f2, index); };
    f->getProperties().set ("param", index);
    tag (*f, area, tab);
    addAndMakeVisible (f);
    controlsFor[static_cast<size_t> (index)].push_back (f);
    return f;
}

ayx::gui::ChoiceBox* AyjaxNightEditor::addChoice (int index, const juce::String& caption, int area, int tab)
{
    auto* c = new ayx::gui::ChoiceBox (*proc.apvts.getParameter (def (index).id), caption);
    owned.emplace_back (c);
    c->setTooltip (def (index).tip);
    c->getProperties().set ("param", index);
    tag (*c, area, tab);
    addAndMakeVisible (c);
    return c;
}

Chip* AyjaxNightEditor::addToggle (int index, const juce::String& text, int area, int tab, int layer)
{
    auto* c = new Chip (text);
    owned.emplace_back (c);
    c->setClickingTogglesState (true);
    c->setTooltip (def (index).tip);
    c->getProperties().set ("param", index);
    tag (*c, area, tab, layer);
    addAndMakeVisible (c);
    attachments.push_back (std::make_unique<juce::ButtonParameterAttachment> (*proc.apvts.getParameter (def (index).id), *c, nullptr));
    return c;
}

void AyjaxNightEditor::addChoiceChips (int index, const juce::StringArray& labels, const juce::StringArray& tips, std::vector<Chip*>& out, int area)
{
    for (int i = 0; i < labels.size(); ++i)
    {
        auto* c = new Chip (labels[i]);
        owned.emplace_back (c);
        c->setClickingTogglesState (false);
        c->setTooltip (tips[i].isNotEmpty() ? tips[i] : def (index).tip);
        c->onClick = [this, index, i] { proc.setParamReal (index, static_cast<float> (i)); };
        c->getProperties().set ("param", index);
        c->getProperties().set ("choice", i);
        tag (*c, area);
        addAndMakeVisible (c);
        out.push_back (c);
    }
}

void AyjaxNightEditor::place (juce::Component* c, float x, float y, float w, float h)
{
    c->setBounds (juce::Rectangle<float> (x * k, y * k, w * k, h * k).toNearestInt());
}

//==============================================================================
void AyjaxNightEditor::setEditOpen (bool open)
{
    editOpen = open;
    if (open && ideaOpen) setIdeaOpen (false);
    editChip.setToggleState (open, juce::dontSendNotification);
    for (int t = 0; t < 4; ++t) editTabs[static_cast<size_t> (t)]->setToggleState (t == editTab, juce::dontSendNotification);
    updateVisibility();
    background.invalidatePanels();
}

void AyjaxNightEditor::setIdeaOpen (bool open)
{
    ideaOpen = open;
    if (open && editOpen) { editOpen = false; editChip.setToggleState (false, juce::dontSendNotification); }
    ideaChip.setToggleState (open, juce::dontSendNotification);
    {
        const juce::ScopedLock sl (proc.ideaLock());
        proc.ideaSession().panelOpen = open;
    }
    if (open) ideaPanel->refresh();
    updateVisibility();
    background.invalidatePanels();
}

void AyjaxNightEditor::setBrowserOpen (bool open)
{
    browserOpen = open;
    if (open) { browser.refresh(); browser.grabKeyboardFocus(); }
    updateVisibility();
    background.invalidatePanels();
}

void AyjaxNightEditor::updateVisibility()
{
    int eng[2];
    for (int L = 0; L < 2; ++L) eng[L] = juce::roundToInt (proc.getParamReal (lp (L, AEngine)));

    for (auto* c : getChildren())
    {
        const auto& pr = c->getProperties();
        if (! pr.contains ("area")) continue;
        const int area = pr["area"], tab = pr["tab"], layer = pr["layer"], engine = pr["engine"];
        bool vis = ! browserOpen && ! ideaOpen;
        if (area == AreaMain) vis = vis && ! editOpen;
        if (area == AreaEdit) vis = vis && editOpen && tab == editTab;
        if (engine >= 0) vis = vis && layer >= 0 && engine == eng[layer];
        c->setVisible (vis);
    }
    for (auto* c : editTabs) if (c != nullptr) c->setVisible (editOpen && ! browserOpen && ! ideaOpen);
    if (ideaPanel != nullptr) ideaPanel->setVisible (ideaOpen && ! browserOpen);
    browser.setVisible (browserOpen);
    if (browserOpen) browser.toFront (false);
    keyboard.repaint();
}

//==============================================================================
void AyjaxNightEditor::resized()
{
    k = static_cast<float> (getWidth()) / baseW;
    lnf.menuScale = k;
    background.setBounds (getLocalBounds());
    titles.clear(); glassMain.clear(); glassEdit.clear(); separators.clear();

    // Kopf
    place (&prevBtn, 316.f, 17.f, 28.f, 28.f);
    place (&presetButton, 352.f, 17.f, 396.f, 28.f);
    place (&nextBtn, 756.f, 17.f, 28.f, 28.f);
    place (&diceBtn, 792.f, 17.f, 28.f, 28.f);
    place (&ideaChip, 866.f, 19.f, 76.f, 24.f);
    place (&editChip, 950.f, 19.f, 76.f, 24.f);
    place (&meter, 1050.f, 15.f, 12.f, 32.f);

    auto byParam = [this] (int param, bool knobs) -> std::vector<juce::Component*>
    {
        std::vector<juce::Component*> out;
        for (auto* c : getChildren())
            if (static_cast<int> (c->getProperties().getWithDefault ("param", -1)) == param && (dynamic_cast<Knob*> (c) != nullptr) == knobs
                && dynamic_cast<Fader*> (c) == nullptr)
                out.push_back (c);
        return out;
    };
    auto placeAll = [this, &byParam] (int param, bool knobs, float x, float y, float w, float h) { for (auto* c : byParam (param, knobs)) place (c, x, y, w, h); };
    auto fader = [this] (int param, float x, float y, float w)
    {
        for (auto* c : controlsFor[static_cast<size_t> (param)])
            if (dynamic_cast<Fader*> (c) != nullptr) place (c, x, y, w, 34.f);
    };

    //==========================================================================
    // Hauptseite
    for (int L = 0; L < 2; ++L)
    {
        const float cy = L == 0 ? 62.f : 306.f;
        place (cards[static_cast<size_t> (L)], 24.f, cy, 328.f, 234.f);
        cards[static_cast<size_t> (L)]->k = k;
        place (layerOn[static_cast<size_t> (L)], 72.f, cy + 13.f, 48.f, 24.f);
        for (int e = 0; e < static_cast<int> (EngineType::NumTypes); ++e)
        {
            const auto& ks = engineKnobs[static_cast<size_t> (L)][static_cast<size_t> (e)];
            for (size_t i = 0; i < ks.size(); ++i) place (ks[i], 24.f + 22.f + static_cast<float> (i) * 104.f, cy + 132.f, 64.f, 92.f);
        }
    }
    place (pad, 368.f, 62.f, 364.f, 350.f);
    place (blendFader, 380.f, 422.f, 340.f, 34.f);
    place (gritFader, 380.f, 463.f, 340.f, 34.f);
    place (motionFader, 380.f, 504.f, 340.f, 34.f);

    // CHORDS
    glassMain.push_back ({ 748.f, 62.f, 328.f, 262.f });
    titles.push_back ({ { 764.f, 72.f, 200.f, 16.f }, "CHORDS", AreaMain, -1 });
    placeAll (ScaleOn, false, 764.f, 96.f, 66.f, 24.f);
    placeAll (ScaleRoot, false, 836.f, 96.f, 74.f, 24.f);
    placeAll (ScaleType, false, 916.f, 96.f, 144.f, 24.f);
    {
        const float cw = (296.f - 4.f * 6.f) / 5.f;
        for (size_t i = 0; i < chordChips.size(); ++i)
            place (chordChips[i], 764.f + static_cast<float> (i % 5) * (cw + 6.f), 130.f + static_cast<float> (i / 5) * 30.f, cw, 24.f);
        // ARP in den beiden freien Feldern der letzten Reihe
        placeAll (ArpOn, false, 764.f + 3.f * (cw + 6.f), 190.f, cw, 24.f);
        placeAll (ArpDiv, false, 764.f + 4.f * (cw + 6.f), 190.f, cw, 24.f);
    }
    fader (Strum, 764.f, 226.f, 296.f);
    fader (Humanize, 764.f, 270.f, 296.f);

    // ATMOS + OUTPUT
    glassMain.push_back ({ 748.f, 334.f, 328.f, 206.f });
    titles.push_back ({ { 764.f, 344.f, 200.f, 16.f }, "ATMOS", AreaMain, -1 });
    {
        const float cw = (296.f - 2.f * 6.f) / 3.f;
        for (size_t i = 0; i < atmosChips.size(); ++i)
            place (atmosChips[i], 764.f + static_cast<float> (i % 3) * (cw + 6.f), 368.f + static_cast<float> (i / 3) * 30.f, cw, 24.f);
    }
    fader (AtmosLevel, 764.f, 432.f, 296.f);
    separators.push_back ({ 764.f, 478.f, 296.f, 1.f });
    fader (Out, 764.f, 492.f, 296.f);

    //==========================================================================
    // EDIT
    glassEdit.push_back ({ 24.f, 58.f, 1052.f, 488.f });
    for (int t = 0; t < 4; ++t) place (editTabs[static_cast<size_t> (t)], 40.f + static_cast<float> (t) * 96.f, 72.f, 90.f, 24.f);
    {
        const float w = 58.f, h = 86.f, gap = 4.f, y1 = 136.f, y2 = 316.f;
        auto knobRow = [&] (std::initializer_list<int> ps, float x, float y, int layer = -1)
        {
            for (int pa : ps)
            {
                const int idx = layer >= 0 ? lp (layer, pa) : pa;
                for (auto* c : controlsFor[static_cast<size_t> (idx)])
                    if (auto* kb = dynamic_cast<Knob*> (c); kb != nullptr && static_cast<int> (kb->getProperties()["area"]) == AreaEdit) place (kb, x, y, w, h);
                x += w + gap;
            }
            return x;
        };
        auto title = [&] (float x, float y, const juce::String& t, int tab) { titles.push_back ({ { x, y - 22.f, 220.f, 14.f }, t, AreaEdit, tab }); };
        auto tw = [] (const juce::String& t) { return ui::textWidth (ui::caps (10.5f), t) + 12.f; };

        // SOUND A / B
        for (int L = 0; L < 2; ++L)
        {
            const int tab = L == 0 ? TabSoundA : TabSoundB;
            title (48.f, y1, "LEVEL AND TUNING", tab);
            knobRow ({ ALevel, AOctave, ADetune, APan }, 48.f, y1, L);
            title (330.f, y1, "FILTER", tab);
            knobRow ({ ACutoff, AReso, AFenvAmt, AKeytrack }, 330.f, y1, L);
            title (48.f, y2, "VOLUME ENVELOPE", tab);
            knobRow ({ AAttack, ADecay, ASustain, ARelease }, 48.f, y2, L);
            title (330.f, y2, "FILTER ENVELOPE", tab);
            knobRow ({ AFAttack, AFDecay, AFSustain, AFRelease }, 330.f, y2, L);
            title (612.f, y1, "PITCH ENVELOPE", tab);
            knobRow ({ APitchEnv, APitchTime }, 612.f, y1, L);
            title (612.f, y2, "LOW CUT AND CLICK", tab);
            knobRow ({ ALowCut, AClick }, 612.f, y2, L);
        }

        // MOD
        float x = 48.f;
        title (x, y1, "LFO 1  FILTER", TabMod);
        placeAll (L1Shape, false, x + tw ("LFO 1  FILTER"), y1 - 25.f, 92.f, 20.f);
        placeAll (L1Sync, false, x + tw ("LFO 1  FILTER") + 96.f, y1 - 25.f, 48.f, 20.f);
        knobRow ({ L1Rate }, x, y1); placeAll (L1Div, false, x + 62.f, y1 + 14.f, 66.f, 22.f); knobRow ({ L1Depth }, x + 132.f, y1);
        x = 360.f;
        title (x, y1, "LFO 2  VOLUME", TabMod);
        placeAll (L2Shape, false, x + tw ("LFO 2  VOLUME"), y1 - 25.f, 92.f, 20.f);
        placeAll (L2Sync, false, x + tw ("LFO 2  VOLUME") + 96.f, y1 - 25.f, 48.f, 20.f);
        knobRow ({ L2Rate }, x, y1); placeAll (L2Div, false, x + 62.f, y1 + 14.f, 66.f, 22.f); knobRow ({ L2Depth }, x + 132.f, y1);
        x = 690.f;
        title (x, y1, "DRIFT", TabMod);
        knobRow ({ DriftRate, DriftPitch, DriftCutoff, DriftPan }, x, y1);
        title (48.f, y2, "VOICE", TabMod);
        placeAll (PolyMode, false, 48.f, y2 + 8.f, 76.f, 24.f);
        placeAll (Legato, false, 48.f, y2 + 40.f, 76.f, 24.f);
        knobRow ({ Glide, VibDepth, VibRate }, 132.f, y2);
        title (360.f, y2, "PLAY", TabMod);
        knobRow ({ VelSens, BendRange, Tune, Width, Bpm }, 360.f, y2);
        title (700.f, y2, "ARP", TabMod);
        placeAll (ArpMode, false, 700.f + tw ("ARP"), y2 - 25.f, 92.f, 20.f);
        knobRow ({ ArpOct, ArpGate }, 700.f, y2);

        // FX
        x = 48.f;
        title (x, y1, "TAPE", TabFx); placeAll (TapeOn, false, x + tw ("TAPE"), y1 - 25.f, 42.f, 20.f);
        x = knobRow ({ TapeDrive, TapeCrush, TapeNoise, TapeTone }, x, y1) + 28.f;
        title (x, y1, "WOBBLE", TabFx); placeAll (WobOn, false, x + tw ("WOBBLE"), y1 - 25.f, 42.f, 20.f);
        x = knobRow ({ WobDepth, WobRate }, x, y1) + 28.f;
        title (x, y1, "CHORUS", TabFx); placeAll (ChoOn, false, x + tw ("CHORUS"), y1 - 25.f, 42.f, 20.f);
        x = knobRow ({ ChoMix, ChoRate, ChoDepth }, x, y1) + 28.f;
        title (x, y1, "WARP", TabFx);
        placeAll (WarpType, false, x + tw ("WARP"), y1 - 25.f, 84.f, 20.f);
        placeAll (WarpSync, false, x + tw ("WARP") + 88.f, y1 - 25.f, 48.f, 20.f);
        placeAll (WarpDiv, false, x + tw ("WARP") + 140.f, y1 - 25.f, 64.f, 20.f);
        knobRow ({ WarpAmount, WarpRate, WarpMix }, x, y1);
        x = 48.f;
        title (x, y2, "DELAY", TabFx);
        placeAll (DlyOn, false, x + tw ("DELAY"), y2 - 25.f, 42.f, 20.f);
        placeAll (DlySync, false, x + tw ("DELAY") + 46.f, y2 - 25.f, 48.f, 20.f);
        placeAll (DlyDiv, false, x + tw ("DELAY") + 98.f, y2 - 25.f, 64.f, 20.f);
        x = knobRow ({ DlyMix, DlyTime, DlyFeedback, DlyTone }, x, y2) + 28.f;
        title (x, y2, "HALL", TabFx);
        placeAll (RevOn, false, x + tw ("HALL"), y2 - 25.f, 42.f, 20.f);
        place (&hallType, x + tw ("HALL") + 46.f, y2 - 25.f, 84.f, 20.f);
        x = knobRow ({ RevMix, RevSize, RevDecay, RevPredelay, RevDamp }, x, y2) + 28.f;
        title (x, y2, "SHIMMER / REVERSE", TabFx);
        x = knobRow ({ ShimMix, RvsMix, RvsLen }, x, y2) + 28.f;
        title (x, y2, "PUMP", TabFx);
        placeAll (PumpDiv, false, x + tw ("PUMP"), y2 - 25.f, 64.f, 20.f);
        knobRow ({ PumpAmount }, x, y2);
    }

    browser.setBounds (juce::Rectangle<float> (24.f * k, 58.f * k, 1052.f * k, 488.f * k).toNearestInt());
    ideaPanel->setBounds (juce::Rectangle<float> (24.f * k, 58.f * k, 1052.f * k, 488.f * k).toNearestInt());
    ideaPanel->setScale (k);
    browser.setScale (k);
    keyboard.setBounds (juce::Rectangle<float> (24.f * k, 556.f * k, 1052.f * k, 148.f * k).toNearestInt());
    if (entry != nullptr) entry.reset();
    updateVisibility();
    background.invalidatePanels();
}

void AyjaxNightEditor::paintPanels (juce::Graphics& g)
{
    const auto& t = lnf.tk();
    auto R = [this] (juce::Rectangle<float> r) { return juce::Rectangle<float> (r.getX() * k, r.getY() * k, r.getWidth() * k, r.getHeight() * k); };

    // Wortmarke
    g.setFont (ui::display (15.f * k));
    g.setColour (t.textHi);
    const juce::String word ("AYJAX");
    const float ww = ui::textWidth (ui::display (15.f * k), word);
    g.drawText (word, R ({ 28.f, 18.f, 200.f, 26.f }), juce::Justification::centredLeft, false);
    g.setColour (t.accentText);
    g.drawText ("NIGHT", juce::Rectangle<float> (28.f * k + ww + 10.f * k, 18.f * k, 200.f * k, 26.f * k), juce::Justification::centredLeft, false);

    // Kategorie über dem Preset-Namen
    const juce::String cat = (proc.getPresetKey().startsWith ("user:") ? proc.getPresetCategory() + "  USER" : proc.getPresetCategory()).toUpperCase();
    ayx::gui::drawCaps (g, cat, R ({ 352.f, 4.f, 396.f, 12.f }), 9.5f * k, t.textLo, juce::Justification::centred, ui::Medium);

    if (browserOpen || ideaOpen) return;
    const int area = editOpen ? AreaEdit : AreaMain;
    for (const auto& r : (editOpen ? glassEdit : glassMain)) ui::drawGlass (g, R (r), ui::radiusPanel * k, t, k);
    if (! editOpen)
        for (size_t i = 0; i < separators.size(); ++i)
            if (separators[i].getHeight() < 2.f) ui::drawSeparator (g, separators[i].getX() * k, separators[i].getRight() * k, separators[i].getY() * k, t, k);
    for (const auto& ti : titles)
        if (ti.area == area && (ti.tab == -1 || ti.tab == editTab))
            ayx::gui::drawCaps (g, ti.text, R (ti.r), 10.5f * k, t.textLo, juce::Justification::centredLeft, ui::SemiBold);
}

//==============================================================================
void AyjaxNightEditor::timerCallback()
{
    constexpr float dt = 1.f / 30.f;
    if (proc.getPresetKey() != lastPresetKey || presetButton.getButtonText() != proc.getPresetName())
    {
        lastPresetKey = proc.getPresetKey();
        presetButton.setButtonText (proc.getPresetName());
        tableCache = proc.getMacroTable();
        background.invalidatePanels();
    }
    if (++tableRefresh >= 15) { tableRefresh = 0; tableCache = proc.getMacroTable(); }

    // Engine-Wechsel / Layer an-aus (auch durch Automation oder Preset)
    bool vis = false;
    for (int L = 0; L < 2; ++L)
    {
        const int e = juce::roundToInt (proc.getParamReal (lp (L, AEngine)));
        if (e != lastEngine[static_cast<size_t> (L)]) { lastEngine[static_cast<size_t> (L)] = e; vis = true; }
        const bool on = proc.getParamReal (lp (L, AOn)) > 0.5f;
        if (on != lastOn[static_cast<size_t> (L)]) { lastOn[static_cast<size_t> (L)] = on; vis = true; }
    }
    if (vis) updateVisibility();

    const float pl = proc.takePeak (0), pr = proc.takePeak (1);
    const float level = std::max (pl, pr);

    // Karten: Bild nach den drei Reglern der Engine
    for (int L = 0; L < 2; ++L)
    {
        ayx::gui::EngineView v;
        v.engine = lastEngine[static_cast<size_t> (L)];
        v.on = lastOn[static_cast<size_t> (L)];
        v.source = proc.getLayerSource (L);
        const auto& ps = engineParams (v.engine);
        auto n01 = [this, L] (int pa) { return proc.effectiveNorm (lp (L, pa)); };
        v.p1 = n01 (ps[0]); v.p2 = n01 (ps[1]); v.p3 = n01 (ps[2]);
        auto* card = cards[static_cast<size_t> (L)];
        card->setView (v);
        if (card->isVisible()) card->tick (dt, v.on ? level : 0.f);
    }
    blendFader->setDimmed (! lastOn[1]);

    // XY-Feld
    pad->setGhost (proc.effectiveMacro (MacroMood), proc.effectiveMacro (MacroSpace));
    pad->setActivity (level);
    if (pad->isVisible()) pad->tick (dt);

    // Auswahl-Chips mit ihren Parametern abgleichen
    for (auto* group : { &chordChips, &atmosChips })
        for (auto* c : *group)
            c->setToggleState (juce::roundToInt (proc.getParamReal (c->getProperties()["param"])) == static_cast<int> (c->getProperties()["choice"]), juce::dontSendNotification);

    // Tastatur: Skala neu zeichnen, wenn sie sich ändert
    const int sig = (proc.getParamReal (ScaleOn) > 0.5f ? 1000 : 0) + juce::roundToInt (proc.getParamReal (ScaleRoot)) * 16 + juce::roundToInt (proc.getParamReal (ScaleType));
    if (sig != lastScaleSig) { lastScaleSig = sig; keyboard.repaint(); }

    // MIDI Learn
    const int learn = proc.getLearnTarget();
    if (learn != lastLearn)
    {
        lastLearn = learn;
        for (auto& list : controlsFor)
            for (auto* c : list)
            {
                const bool on = learn >= 0 && static_cast<int> (c->getProperties()["param"]) == learn;
                if (auto* kb = dynamic_cast<Knob*> (c)) kb->setLearning (on);
                else if (auto* f = dynamic_cast<Fader*> (c)) f->setLearning (on);
            }
        pad->setLearning (learn == Mood ? 0 : (learn == Space ? 1 : -1));
    }

    // Punkte: wohin die Makros einen Regler gerade schieben
    for (int i = Motion + 1; i < Count; ++i)
    {
        auto& list = controlsFor[static_cast<size_t> (i)];
        if (list.empty()) continue;
        bool targeted = false;
        for (int e = 0; e < tableCache.count && ! targeted; ++e) targeted = tableCache.entries[static_cast<size_t> (e)].target == i;
        for (auto* c : list)
        {
            if (! c->isVisible()) continue;
            const float eff = targeted ? proc.effectiveNorm (i) : -1.f;
            if (auto* kb = dynamic_cast<Knob*> (c))
            {
                const float own = static_cast<float> (kb->valueToProportionOfLength (kb->getValue()));
                kb->setDot (targeted && std::abs (eff - own) > 0.004f ? eff : -1.f);
            }
            else if (auto* f = dynamic_cast<Fader*> (c)) f->setDot (eff);
        }
    }

    if (ideaPanel->isVisible()) ideaPanel->tick();
    meter.setLevel (pl, pr);
    for (int n = 24; n < 109; ++n)
    {
        const bool down = proc.keyboardState.isNoteOnForChannels (0xffff, n);
        if (down && ! lastDown[static_cast<size_t> (n)]) background.pulse ((static_cast<float> (n) - 36.f) / 60.f, 0.9f);
        lastDown[static_cast<size_t> (n)] = down;
    }
    background.advance (level, proc.getParamReal (Mood) * 0.01f, proc.getParamReal (Space) * 0.01f,
                        proc.getParamReal (Grit) * 0.01f, proc.getParamReal (Motion) * 0.01f);
}

bool AyjaxNightEditor::keyPressed (const juce::KeyPress& key)
{
    if (entry != nullptr) return false;
    if (key == juce::KeyPress::leftKey)  { proc.stepPreset (-1); return true; }
    if (key == juce::KeyPress::rightKey) { proc.stepPreset (1); return true; }
    if (key == juce::KeyPress::escapeKey && browserOpen) { setBrowserOpen (false); return true; }
    if (key == juce::KeyPress::escapeKey && editOpen) { setEditOpen (false); return true; }
    if (key == juce::KeyPress::escapeKey && ideaOpen) { setIdeaOpen (false); return true; }
    return false;
}

//==============================================================================
void AyjaxNightEditor::showParamMenu (juce::Component& target, int param)
{
    const int cc = proc.ccForParam (param);
    juce::PopupMenu m;
    m.addItem (1, "Reset to default");
    m.addSeparator();
    if (proc.getLearnTarget() == param) m.addItem (3, "Cancel MIDI Learn");
    else m.addItem (2, "MIDI Learn");
    if (cc >= 0) m.addItem (4, "Forget MIDI (CC " + juce::String (cc) + ")");
    m.setLookAndFeel (&lnf);
    juce::Component::SafePointer<AyjaxNightEditor> sp (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&target), [sp, param] (int r)
    {
        auto* ed = sp.getComponent();
        if (ed == nullptr) return;
        if (r == 1)
        {
            auto* prm = ed->proc.apvts.getParameter (def (param).id);
            prm->beginChangeGesture(); prm->setValueNotifyingHost (prm->getDefaultValue()); prm->endChangeGesture();
        }
        else if (r == 2) ed->proc.startMidiLearn (param);
        else if (r == 3) ed->proc.cancelMidiLearn();
        else if (r == 4) ed->proc.forgetMidi (param);
    });
}

void AyjaxNightEditor::showPadMenu()
{
    juce::PopupMenu m;
    m.addItem (1, "Back to the middle (preset as made)");
    m.addSeparator();
    m.addItem (2, "MIDI Learn: left/right (MOOD)");
    m.addItem (3, "MIDI Learn: down/up (SPACE)");
    if (proc.ccForParam (Mood) >= 0) m.addItem (4, "Forget MIDI for MOOD (CC " + juce::String (proc.ccForParam (Mood)) + ")");
    if (proc.ccForParam (Space) >= 0) m.addItem (5, "Forget MIDI for SPACE (CC " + juce::String (proc.ccForParam (Space)) + ")");
    if (proc.getLearnTarget() >= 0) m.addItem (6, "Cancel MIDI Learn");
    m.setLookAndFeel (&lnf);
    juce::Component::SafePointer<AyjaxNightEditor> sp (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (pad), [sp] (int r)
    {
        auto* ed = sp.getComponent();
        if (ed == nullptr) return;
        if (r == 1) { ed->proc.setParamReal (Mood, def (Mood).def); ed->proc.setParamReal (Space, def (Space).def); }
        else if (r == 2) ed->proc.startMidiLearn (Mood);
        else if (r == 3) ed->proc.startMidiLearn (Space);
        else if (r == 4) ed->proc.forgetMidi (Mood);
        else if (r == 5) ed->proc.forgetMidi (Space);
        else if (r == 6) ed->proc.cancelMidiLearn();
    });
}

void AyjaxNightEditor::showHallTypes()
{
    struct HallType { const char* name; float size, decay, pre, damp; };
    static const HallType types[] = { { "ROOM", 18.f, 0.9f, 4.f, 7000.f }, { "CHAMBER", 35.f, 1.8f, 12.f, 6000.f }, { "HALL", 55.f, 3.5f, 20.f, 5000.f },
                                      { "LARGE HALL", 72.f, 6.f, 35.f, 4200.f }, { "CATHEDRAL", 95.f, 12.f, 60.f, 3200.f } };
    juce::PopupMenu m;
    for (int i = 0; i < 5; ++i) m.addItem (i + 1, types[i].name);
    m.setLookAndFeel (&lnf);
    juce::Component::SafePointer<AyjaxNightEditor> sp (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&hallType), [sp] (int r)
    {
        auto* ed = sp.getComponent();
        if (ed == nullptr || r <= 0) return;
        const auto& t = types[r - 1];
        ed->proc.setParamReal (RevSize, t.size);
        ed->proc.setParamReal (RevDecay, t.decay);
        ed->proc.setParamReal (RevPredelay, t.pre);
        ed->proc.setParamReal (RevDamp, t.damp);
    });
}

void AyjaxNightEditor::showTextEntry (juce::Slider& slider, juce::RangedAudioParameter& prm)
{
    entry = std::make_unique<juce::TextEditor>();
    entryParam = &prm;
    auto& e = *entry;
    ui::styleField (e, lnf.tk(), k);
    e.setJustification (juce::Justification::centred);
    e.setFont (ui::value (12.f * k));
    e.setText (prm.getCurrentValueAsText(), false);
    e.selectAll();
    const auto b = slider.getBounds();
    const int h = juce::roundToInt (22.f * k);
    const int w = std::max (b.getWidth() + juce::roundToInt (16.f * k), juce::roundToInt (80.f * k));
    e.setBounds (b.getCentreX() - w / 2, b.getBottom() - h, w, h);
    addAndMakeVisible (e);
    e.grabKeyboardFocus();

    auto close = [this]
    {
        juce::Component::SafePointer<AyjaxNightEditor> sp (this);
        juce::MessageManager::callAsync ([sp]
        {
            if (auto* ed = sp.getComponent()) { ed->entry.reset(); ed->entryParam = nullptr; }
        });
    };
    e.onReturnKey = [this, close]
    {
        if (entry != nullptr && entryParam != nullptr)
        {
            const float v = entryParam->getValueForText (entry->getText());
            entryParam->beginChangeGesture();
            entryParam->setValueNotifyingHost (juce::jlimit (0.f, 1.f, v));
            entryParam->endChangeGesture();
        }
        close();
    };
    e.onEscapeKey = close;
    e.onFocusLost = close;
}

juce::String AyjaxNightEditor::layoutReportForTests() const
{
    // Prüft: nichts ragt aus dem Fenster, sichtbare Bedienelemente überlappen sich nicht
    // (Karten sind Hintergrund: Regler liegen auf ihnen; zählt nur, ob sie in ihrer Karte bleiben)
    juce::String problems;
    std::vector<juce::Component*> vis, backs;
    for (auto* c : getChildren())
    {
        if (! c->isVisible() || c == &background || c == &browser) continue;
        if (c == ideaPanel.get()) problems << ideaPanel->layoutReport();
        if (c->getProperties().contains ("backdrop")) backs.push_back (c); else vis.push_back (c);
    }
    auto name = [] (juce::Component* c)
    {
        if (auto* kb = dynamic_cast<Knob*> (c)) return kb->getLabel();
        if (auto* f = dynamic_cast<Fader*> (c)) return f->getLabel();
        if (auto* b = dynamic_cast<juce::Button*> (c)) return b->getButtonText();
        return c->getName();
    };
    for (auto* c : vis)
        if (! getLocalBounds().contains (c->getBounds())) problems << "outside: " << name (c) << c->getBounds().toString() << "; ";
    for (size_t i = 0; i < vis.size(); ++i)
        for (size_t j = i + 1; j < vis.size(); ++j)
            if (vis[i]->getBounds().intersects (vis[j]->getBounds()))
                problems << "overlap: " << name (vis[i]) << vis[i]->getBounds().toString() << " / " << name (vis[j]) << vis[j]->getBounds().toString() << "; ";
    for (auto* c : vis)
        for (auto* b : backs)
        {
            const auto cb = c->getBounds();
            if (cb.intersects (b->getBounds()) && ! b->getBounds().contains (cb))
                problems << "half on a card: " << name (c) << cb.toString() << "; ";
        }
    return problems;
}
