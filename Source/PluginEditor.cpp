#include "PluginEditor.h"
#include "music/Scales.h"

using namespace ayx;
using namespace ayx::params;
using ayx::gui::Knob;
using ayx::gui::Chip;

namespace
{
    // AYJAX NIGHT: fast schwarz, Rauchgrau, Violett und Eisblau (die alten AYJAX-Farben)
    const ui::Palette nightPalette { juce::Colour (0xff07080c), juce::Colour (0xff8d91a2), juce::Colour (0xff9b8cff), juce::Colour (0xff6fd3ff), false };
    const char* const macroHints[4] = { "DARK  -  BRIGHT", "DRY  -  HUGE", "CLEAN  -  BROKEN", "STILL  -  ALIVE" };

    // Bereiche, in denen ein Bedienelement lebt (für die Sichtbarkeit)
    enum Area { AreaMacro = 1, AreaLayer, AreaRight, AreaDetail };

    void tag (juce::Component& c, int area, int layer = -1, int engine = -1, int tab = -1)
    {
        c.getProperties().set ("area", area);
        c.getProperties().set ("layer", layer);
        c.getProperties().set ("engine", engine);
        c.getProperties().set ("tab", tab);
    }

    // Engine-Regler: welche Parameter jede Engine in der Layer-Leiste zeigt
    const std::vector<int>& engineParams (int engine)
    {
        static const std::vector<int> sets[4] = {
            { ABellBright, ABellDecay, ABellInharm },
            { APluckDamp, APluckPick, APluckDecay },
            { APadMorph, APadUnison },
            { AAirVowel, AAirBreath, AAirVibrato } };
        return sets[std::clamp (engine, 0, 3)];
    }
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

    // Makros
    for (int m = 0; m < 4; ++m)
    {
        auto* kb = addKnob (Mood + m, Knob::Style::Big);
        kb->getProperties().set ("caption", def (Mood + m).label);
        tag (*kb, AreaMacro);
        macroKnobs[static_cast<size_t> (m)] = kb;
    }

    // Layer A / B
    for (int L = 0; L < 2; ++L)
    {
        auto* tab = new Chip (L == 0 ? "LAYER A" : "LAYER B");
        owned.emplace_back (tab);
        tab->setClickingTogglesState (false);
        tab->onClick = [this, L] { selectLayer (L); };
        tab->setTooltip ("Edit layer " + juce::String (L == 0 ? "A" : "B") + ". Each note plays both layers.");
        addAndMakeVisible (tab);
        tag (*tab, AreaLayer);
        layerTabs[static_cast<size_t> (L)] = tab;

        auto* on = addToggle (lp (L, AOn), "ON");
        tag (*on, AreaLayer);
        layerOn[static_cast<size_t> (L)] = on;

        for (int e = 0; e < 4; ++e)
            for (int pa : engineParams (e))
            {
                auto* kb = addKnob (lp (L, pa));
                tag (*kb, AreaLayer, L, e);
                engineKnobs[static_cast<size_t> (L)][static_cast<size_t> (e)].push_back (kb);
            }
        for (int pa : { ALevel, AOctave, ADetune, APan, AAttack, ADecay, ASustain, ARelease, ACutoff, AReso, AFenvAmt, AKeytrack })
        {
            auto* kb = addKnob (lp (L, pa));
            tag (*kb, AreaLayer, L);
            layerKnobs[static_cast<size_t> (L)].push_back (kb);
        }
        // DETAIL / MOD: Filter-Hüllkurve des gewählten Layers
        for (int pa : { AFAttack, AFDecay, AFSustain, AFRelease })
        {
            auto* kb = addKnob (lp (L, pa));
            tag (*kb, AreaDetail, L, -1, 0);
        }
    }
    for (int e = 0; e < 4; ++e)
    {
        auto* c = new Chip (engineNames()[e]);
        owned.emplace_back (c);
        c->setClickingTogglesState (false);
        c->onClick = [this, e] { proc.setParamReal (lp (selLayer, AEngine), static_cast<float> (e)); };
        static const char* tips[4] = { "BELL: glassy FM bells.", "PLUCK: soft plucked strings.", "PAD: wide, slow pads.", "AIR: breathy choir voices." };
        c->setTooltip (tips[e]);
        addAndMakeVisible (c);
        tag (*c, AreaLayer);
        engineChips[static_cast<size_t> (e)] = c;
    }
    outKnob = addKnob (Out);
    tag (*outKnob, AreaLayer);
    for (auto* c : { addToggle (PolyMode, "MONO"), addToggle (Legato, "LEGATO") }) tag (*c, AreaLayer);
    tag (*addKnob (Glide), AreaLayer);

    // IDEA
    addChoiceChips (IdeaStyle, { "TRAP", "CLOUD", "DRILL" }, styleChips);
    addChoiceChips (IdeaDensity, { "LOW", "MID", "HIGH" }, densityChips);
    addChoiceChips (IdeaBars, { "2 BARS", "4 BARS" }, barChips);
    for (auto* c : styleChips) tag (*c, AreaRight);
    for (auto* c : densityChips) tag (*c, AreaRight);
    for (auto* c : barChips) tag (*c, AreaRight);
    ideaPlay = new Chip ("PLAY"); ideaNew = new Chip ("NEW"); lockRhythm = new Chip ("RHYTHM"); lockNotes = new Chip ("NOTES");
    for (auto* c : { ideaPlay, ideaNew, lockRhythm, lockNotes }) { owned.emplace_back (c); addAndMakeVisible (c); tag (*c, AreaRight); }
    ideaPlay->setClickingTogglesState (false);
    ideaPlay->onClick = [this] { proc.setIdeaPlaying (! proc.isIdeaPlaying()); };
    ideaPlay->setTooltip ("Play the melody in a loop (song tempo in your DAW, BPM in the standalone).");
    ideaNew->setClickingTogglesState (false);
    ideaNew->onClick = [this] { proc.rerollIdea (lockRhythm->getToggleState(), lockNotes->getToggleState()); };
    ideaNew->setTooltip ("New melody. With RHYTHM or NOTES locked, only the other part changes.");
    lockRhythm->setClickingTogglesState (true);
    lockRhythm->setTooltip ("Lock the rhythm: NEW only changes the notes.");
    lockNotes->setClickingTogglesState (true);
    lockNotes->setTooltip ("Lock the notes: NEW only changes the rhythm.");
    ideaView.onDragOut = [this] { dragIdea(); };
    addAndMakeVisible (ideaView);
    tag (ideaView, AreaRight);
    for (auto* b : { &dragBtn, &saveMidiBtn }) { addAndMakeVisible (b); tag (*b, AreaRight); }
    dragBtn.setTooltip ("Drag this into your DAW to get the melody as a MIDI clip.");
    dragBtn.onClick = [this] { dragIdea(); };
    dragBtn.addMouseListener (this, false);
    saveMidiBtn.setTooltip ("Save the melody as a MIDI file.");
    saveMidiBtn.onClick = [this] { saveIdea(); };

    // PLAY
    scaleChip = addToggle (ScaleOn, "SCALE");
    tag (*scaleChip, AreaRight);
    tag (*addChoice (ScaleRoot, "KEY"), AreaRight);
    tag (*addChoice (ScaleType, ""), AreaRight);
    tag (*addChoice (ChordType, "CHORD"), AreaRight);
    for (int i : { Strum, Humanize, Bpm }) tag (*addKnob (i), AreaRight);

    // DETAIL / MOD
    for (int i : { L1Rate, L1Depth, L2Rate, L2Depth, DriftRate, DriftPitch, DriftCutoff, DriftPan, VelSens, BendRange, Tune, Width }) tag (*addKnob (i), AreaDetail, -1, -1, 0);
    for (int i : { L1Shape, L2Shape, L1Div, L2Div }) tag (*addChoice (i, i == L1Shape || i == L2Shape ? "" : ""), AreaDetail, -1, -1, 0);
    for (int i : { L1Sync, L2Sync }) tag (*addToggle (i, "SYNC"), AreaDetail, -1, -1, 0);
    // DETAIL / FX
    for (int i : { TapeDrive, TapeCrush, TapeNoise, TapeTone, WobDepth, WobRate, ChoMix, ChoRate, ChoDepth, DlyMix, DlyTime, DlyFeedback, DlyTone,
                   RevMix, RevSize, RevDecay, RevPredelay, RevDamp, ShimMix, RvsMix, RvsLen })
        tag (*addKnob (i), AreaDetail, -1, -1, 1);
    for (int i : { TapeOn, WobOn, ChoOn, DlyOn, RevOn }) tag (*addToggle (i, "ON"), AreaDetail, -1, -1, 1);
    tag (*addToggle (DlySync, "SYNC"), AreaDetail, -1, -1, 1);
    tag (*addChoice (DlyDiv, ""), AreaDetail, -1, -1, 1);
    hallType.getProperties().set ("select", true);
    hallType.setTooltip ("Hall presets: from a small room to a cathedral.");
    hallType.onClick = [this] { showHallTypes(); };
    addAndMakeVisible (hallType);
    tag (hallType, AreaDetail, -1, -1, 1);

    for (int t = 0; t < 2; ++t)
    {
        auto* c = new Chip (t == 0 ? "MOD" : "FX");
        owned.emplace_back (c);
        c->setClickingTogglesState (false);
        c->onClick = [this, t] { detailTab = t; setDetailOpen (true); };
        addAndMakeVisible (c);
        detailTabs[static_cast<size_t> (t)] = c;
    }

    // Kopf
    addAndMakeVisible (detailChip);
    detailChip.setClickingTogglesState (false);
    detailChip.setTooltip ("Modulation (LFOs, drift, filter envelope) and all effects.");
    detailChip.onClick = [this] { setDetailOpen (! detailOpen); };
    for (auto* b : { &prevBtn, &nextBtn, &diceBtn }) addAndMakeVisible (b);
    prevBtn.setTooltip ("Previous preset (left arrow key)");
    nextBtn.setTooltip ("Next preset (right arrow key)");
    diceBtn.setTooltip ("Random preset");
    prevBtn.onClick = [this] { proc.stepPreset (-1); };
    nextBtn.onClick = [this] { proc.stepPreset (1); };
    diceBtn.onClick = [this] { browser.randomPreset(); };
    presetButton.getProperties().set ("ghost", true);
    presetButton.setTooltip ("Open the preset browser");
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

    selectLayer (0);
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
Knob* AyjaxNightEditor::addKnob (int index, Knob::Style style)
{
    auto* prm = proc.apvts.getParameter (def (index).id);
    jassert (prm != nullptr);
    auto* kb = new Knob (*prm, style);
    owned.emplace_back (kb);
    kb->setLabel (def (index).label);
    kb->setTooltip (def (index).tip + juce::String ("\nDouble-click: type a value. Right-click: reset or MIDI Learn."));
    kb->onTextEntryRequest = [this] (Knob& k2) { showTextEntry (k2); };
    kb->onContextMenu = [this] (Knob& k2) { showKnobMenu (k2); };
    kb->getProperties().set ("param", index);
    addAndMakeVisible (kb);
    kb->setBufferedToImage (true);          // Regler zeichnen sich nur neu, wenn sie sich ändern
    knobsFor[static_cast<size_t> (index)].push_back (kb);
    return kb;
}

ayx::gui::ChoiceBox* AyjaxNightEditor::addChoice (int index, const juce::String& caption)
{
    auto* c = new ayx::gui::ChoiceBox (*proc.apvts.getParameter (def (index).id), caption);
    owned.emplace_back (c);
    c->setTooltip (def (index).tip);
    c->getProperties().set ("param", index);
    addAndMakeVisible (c);
    return c;
}

Chip* AyjaxNightEditor::addToggle (int index, const juce::String& text)
{
    auto* c = new Chip (text);
    owned.emplace_back (c);
    c->setClickingTogglesState (true);
    c->setTooltip (def (index).tip);
    c->getProperties().set ("param", index);
    addAndMakeVisible (c);
    attachments.push_back (std::make_unique<juce::ButtonParameterAttachment> (*proc.apvts.getParameter (def (index).id), *c, nullptr));
    return c;
}

void AyjaxNightEditor::addChoiceChips (int index, const juce::StringArray& labels, std::vector<Chip*>& out)
{
    for (int i = 0; i < labels.size(); ++i)
    {
        auto* c = new Chip (labels[i]);
        owned.emplace_back (c);
        c->setClickingTogglesState (false);
        c->setTooltip (def (index).tip);
        c->onClick = [this, index, i] { proc.setParamReal (index, static_cast<float> (i)); };
        c->getProperties().set ("param", index);
        c->getProperties().set ("choice", i);
        addAndMakeVisible (c);
        out.push_back (c);
    }
}

void AyjaxNightEditor::place (juce::Component* c, float x, float y, float w, float h)
{
    c->setBounds (juce::Rectangle<float> (x * k, y * k, w * k, h * k).toNearestInt());
}

//==============================================================================
void AyjaxNightEditor::selectLayer (int L)
{
    selLayer = juce::jlimit (0, 1, L);
    for (int i = 0; i < 2; ++i) layerTabs[static_cast<size_t> (i)]->setToggleState (i == selLayer, juce::dontSendNotification);
    lastEngine = { -1, -1 };
    updateVisibility();
    background.invalidatePanels();
}

void AyjaxNightEditor::setDetailOpen (bool open)
{
    detailOpen = open;
    detailChip.setToggleState (open, juce::dontSendNotification);
    for (int t = 0; t < 2; ++t) detailTabs[static_cast<size_t> (t)]->setToggleState (open && t == detailTab, juce::dontSendNotification);
    updateVisibility();
    resized();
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
    const int eng = juce::roundToInt (proc.getParamReal (lp (selLayer, AEngine)));
    for (int e = 0; e < 4; ++e) engineChips[static_cast<size_t> (e)]->setToggleState (e == eng, juce::dontSendNotification);

    for (auto* c : getChildren())
    {
        const auto& pr = c->getProperties();
        if (! pr.contains ("area")) continue;
        const int area = pr["area"], layer = pr["layer"], engine = pr["engine"], tab = pr["tab"];
        bool vis = ! browserOpen;
        if (area == AreaMacro) vis = vis && ! detailOpen;
        if (area == AreaDetail) vis = vis && detailOpen && tab == detailTab;
        if (layer >= 0) vis = vis && layer == selLayer;
        if (engine >= 0) vis = vis && engine == eng;
        c->setVisible (vis);
    }
    for (auto* c : detailTabs) if (c != nullptr) c->setVisible (detailOpen && ! browserOpen);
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
    titles.clear(); glassAlways.clear(); glassMain.clear(); separators.clear();

    // Kopf
    place (&prevBtn, 300.f, 17.f, 28.f, 28.f);
    place (&presetButton, 336.f, 17.f, 328.f, 28.f);
    place (&nextBtn, 670.f, 17.f, 28.f, 28.f);
    place (&diceBtn, 706.f, 17.f, 28.f, 28.f);
    place (detailTabs[0], 790.f, 19.f, 54.f, 24.f);
    place (detailTabs[1], 848.f, 19.f, 46.f, 24.f);
    place (&detailChip, 900.f, 19.f, 84.f, 24.f);
    place (&meter, 1050.f, 15.f, 12.f, 32.f);

    // Makros
    const float ms = 168.f, mgap = 16.f, mx0 = 24.f;
    for (int m = 0; m < 4; ++m) place (macroKnobs[static_cast<size_t> (m)], mx0 + static_cast<float> (m) * (ms + mgap), 62.f, ms, ms);

    // Layer-Leiste
    glassAlways.push_back ({ 24.f, 258.f, 720.f, 284.f });
    for (int L = 0; L < 2; ++L)
    {
        place (layerTabs[static_cast<size_t> (L)], 40.f + static_cast<float> (L) * 146.f, 270.f, 88.f, 24.f);
        place (layerOn[static_cast<size_t> (L)], 132.f + static_cast<float> (L) * 146.f, 270.f, 44.f, 24.f);
        for (int e = 0; e < 4; ++e)
        {
            float x = 40.f;
            for (auto* kb : engineKnobs[static_cast<size_t> (L)][static_cast<size_t> (e)]) { place (kb, x, 306.f, 62.f, 90.f); x += 64.f; }
        }
        const auto& lk = layerKnobs[static_cast<size_t> (L)];
        for (size_t i = 0; i < 4; ++i) place (lk[i], 322.f + static_cast<float> (i) * 64.f, 306.f, 62.f, 90.f);           // LEVEL OCT DETUNE PAN
        for (size_t i = 4; i < 12; ++i) place (lk[i], 40.f + static_cast<float> (i - 4) * 60.f + (i >= 8 ? 16.f : 0.f), 436.f, 58.f, 90.f);   // AMP + FILTER
    }
    for (int e = 0; e < 4; ++e) place (engineChips[static_cast<size_t> (e)], 380.f + static_cast<float> (e) * 66.f, 270.f, 62.f, 24.f);
    separators.push_back ({ 306.f, 308.f, 1.f, 84.f });
    separators.push_back ({ 588.f, 308.f, 1.f, 84.f });
    separators.push_back ({ 548.f, 432.f, 1.f, 94.f });
    place (outKnob, 640.f, 306.f, 62.f, 90.f);
    titles.push_back ({ { 640.f, 296.f, 80.f, 12.f }, "OUTPUT", 9 });
    titles.push_back ({ { 40.f, 414.f, 100.f, 14.f }, "AMP", -1 });
    titles.push_back ({ { 296.f, 414.f, 100.f, 14.f }, "FILTER", -1 });
    titles.push_back ({ { 564.f, 414.f, 100.f, 14.f }, "VOICE", -1 });
    for (auto* c : getChildren())
    {
        const int pi = c->getProperties().getWithDefault ("param", -1);
        if (pi == PolyMode) place (c, 564.f, 444.f, 74.f, 24.f);
        else if (pi == Legato) place (c, 564.f, 476.f, 74.f, 24.f);
        else if (pi == Glide && dynamic_cast<Knob*> (c) != nullptr) place (c, 650.f, 436.f, 62.f, 90.f);
    }

    // IDEA
    glassAlways.push_back ({ 760.f, 62.f, 316.f, 286.f });
    titles.push_back ({ { 776.f, 72.f, 100.f, 16.f }, "IDEA", -1 });
    for (size_t i = 0; i < styleChips.size(); ++i) place (styleChips[i], 776.f + static_cast<float> (i) * 62.f, 96.f, 58.f, 22.f);
    for (size_t i = 0; i < densityChips.size(); ++i) place (densityChips[i], 776.f + static_cast<float> (i) * 54.f, 124.f, 50.f, 22.f);
    for (size_t i = 0; i < barChips.size(); ++i) place (barChips[i], 944.f + static_cast<float> (i) * 60.f, 124.f, 56.f, 22.f);
    place (&ideaView, 776.f, 154.f, 284.f, 104.f);
    place (ideaPlay, 776.f, 268.f, 58.f, 24.f);
    place (ideaNew, 840.f, 268.f, 54.f, 24.f);
    place (lockRhythm, 906.f, 268.f, 74.f, 24.f);
    place (lockNotes, 986.f, 268.f, 74.f, 24.f);
    place (&dragBtn, 776.f, 304.f, 138.f, 28.f);
    place (&saveMidiBtn, 922.f, 304.f, 138.f, 28.f);

    // PLAY
    glassAlways.push_back ({ 760.f, 358.f, 316.f, 184.f });
    titles.push_back ({ { 776.f, 368.f, 100.f, 16.f }, "PLAY", -1 });
    for (auto* c : getChildren())
    {
        const int pi = c->getProperties().getWithDefault ("param", -1);
        const bool isKnob = dynamic_cast<Knob*> (c) != nullptr;
        if (pi == ScaleOn) place (c, 776.f, 390.f, 70.f, 24.f);
        else if (pi == ScaleRoot) place (c, 852.f, 390.f, 78.f, 24.f);
        else if (pi == ScaleType) place (c, 936.f, 390.f, 124.f, 24.f);
        else if (pi == ChordType) place (c, 776.f, 420.f, 284.f, 24.f);
        else if (pi == Strum && isKnob) place (c, 790.f, 452.f, 62.f, 86.f);
        else if (pi == Humanize && isKnob) place (c, 886.f, 452.f, 62.f, 86.f);
        else if (pi == Bpm && isKnob) place (c, 982.f, 452.f, 62.f, 86.f);
    }

    // DETAIL (über den Makros)
    if (detailOpen) glassMain.push_back ({ 24.f, 58.f, 720.f, 194.f });
    {
        const float w = 50.f, h = 70.f, y1 = 82.f, y2 = 176.f;
        auto knob = [&] (int param, float x, float y) { for (auto* kb : knobsFor[static_cast<size_t> (param)]) if (static_cast<int> (kb->getProperties()["area"]) == AreaDetail) place (kb, x, y, w, h); };
        auto other = [&] (int param, bool knobs, float x, float y, float cw, float ch)
        {
            for (auto* c : getChildren())
                if (static_cast<int> (c->getProperties().getWithDefault ("param", -1)) == param && (dynamic_cast<Knob*> (c) != nullptr) == knobs
                    && static_cast<int> (c->getProperties().getWithDefault ("area", 0)) == AreaDetail)
                    place (c, x, y, cw, ch);
        };
        auto title = [&] (float x, float y, const juce::String& t, int tab) { titles.push_back ({ { x, y - 18.f, 120.f, 14.f }, t, tab }); };
        auto tw = [] (const juce::String& t) { return ui::textWidth (ui::caps (10.5f), t) + 12.f; };

        // MOD: LFO 1 | LFO 2 | FILTER ENV  /  DRIFT | PLAY
        float x = 44.f;
        title (x, y1, "LFO 1", 0);
        other (L1Shape, false, x + tw ("LFO 1"), y1 - 21.f, 92.f, 18.f);
        other (L1Sync, false, x + tw ("LFO 1") + 96.f, y1 - 21.f, 46.f, 18.f);
        knob (L1Rate, x, y1); other (L1Div, false, x + 54.f, y1 + 10.f, 64.f, 20.f); knob (L1Depth, x + 124.f, y1);
        x = 250.f;
        title (x, y1, "LFO 2", 0);
        other (L2Shape, false, x + tw ("LFO 2"), y1 - 21.f, 92.f, 18.f);
        other (L2Sync, false, x + tw ("LFO 2") + 96.f, y1 - 21.f, 46.f, 18.f);
        knob (L2Rate, x, y1); other (L2Div, false, x + 54.f, y1 + 10.f, 64.f, 20.f); knob (L2Depth, x + 124.f, y1);
        x = 470.f;
        title (x, y1, "FILTER ENV", 0);
        for (int L = 0; L < 2; ++L)
        {
            float fx = x;
            for (int pa : { AFAttack, AFDecay, AFSustain, AFRelease }) { for (auto* kb : knobsFor[static_cast<size_t> (lp (L, pa))]) place (kb, fx, y1, w, h); fx += w + 2.f; }
        }
        x = 44.f;
        title (x, y2, "DRIFT", 0);
        for (int pa : { DriftRate, DriftPitch, DriftCutoff, DriftPan }) { knob (pa, x, y2); x += w + 2.f; }
        x += 18.f;
        title (x, y2, "PLAY", 0);
        for (int pa : { VelSens, BendRange, Tune, Width }) { knob (pa, x, y2); x += w + 2.f; }

        // FX: TAPE | WOBBLE | CHORUS  /  DELAY | HALL | SHIMMER + REVERSE
        x = 44.f;
        title (x, y1, "TAPE", 1); other (TapeOn, false, x + tw ("TAPE"), y1 - 21.f, 40.f, 18.f);
        for (int pa : { TapeDrive, TapeCrush, TapeNoise, TapeTone }) { knob (pa, x, y1); x += w + 2.f; }
        x += 16.f;
        title (x, y1, "WOBBLE", 1); other (WobOn, false, x + tw ("WOBBLE"), y1 - 21.f, 40.f, 18.f);
        for (int pa : { WobDepth, WobRate }) { knob (pa, x, y1); x += w + 2.f; }
        x += 16.f;
        title (x, y1, "CHORUS", 1); other (ChoOn, false, x + tw ("CHORUS"), y1 - 21.f, 40.f, 18.f);
        for (int pa : { ChoMix, ChoRate, ChoDepth }) { knob (pa, x, y1); x += w + 2.f; }
        x = 44.f;
        title (x, y2, "DELAY", 1);
        other (DlyOn, false, x + tw ("DELAY"), y2 - 21.f, 40.f, 18.f);
        other (DlySync, false, x + tw ("DELAY") + 44.f, y2 - 21.f, 46.f, 18.f);
        other (DlyDiv, false, x + tw ("DELAY") + 94.f, y2 - 21.f, 62.f, 18.f);
        for (int pa : { DlyMix, DlyTime, DlyFeedback, DlyTone }) { knob (pa, x, y2); x += w + 2.f; }
        x += 16.f;
        title (x, y2, "HALL", 1);
        other (RevOn, false, x + tw ("HALL"), y2 - 21.f, 40.f, 18.f);
        place (&hallType, x + tw ("HALL") + 44.f, y2 - 21.f, 80.f, 18.f);
        for (int pa : { RevMix, RevSize, RevDecay, RevPredelay, RevDamp }) { knob (pa, x, y2); x += w + 2.f; }
        x += 16.f;
        title (x, y2, "SHIMMER / REVERSE", 1);
        for (int pa : { ShimMix, RvsMix, RvsLen }) { knob (pa, x, y2); x += w + 2.f; }
    }

    browser.setBounds (juce::Rectangle<float> (24.f * k, 58.f * k, 1052.f * k, 488.f * k).toNearestInt());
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
    ayx::gui::drawCaps (g, cat, R ({ 336.f, 4.f, 328.f, 12.f }), 9.5f * k, t.textLo, juce::Justification::centred, ui::Medium);

    if (browserOpen) return;

    if (! detailOpen)
    {
        const float ms = 168.f, mgap = 16.f, mx0 = 24.f;
        for (int m = 0; m < 4; ++m)
            ayx::gui::drawCaps (g, macroHints[m], R ({ mx0 + static_cast<float> (m) * (ms + mgap), 232.f, ms, 14.f }), 9.5f * k, t.textLo, juce::Justification::centred, ui::Medium);
    }
    for (const auto& r : glassMain) ui::drawGlass (g, R (r), ui::radiusPanel * k, t, k);
    for (const auto& r : glassAlways) ui::drawGlass (g, R (r), ui::radiusPanel * k, t, k);
    for (const auto& s : separators) ui::drawVSeparator (g, s.getX() * k, s.getY() * k, s.getBottom() * k, t, k);

    for (const auto& ti : titles)
    {
        const bool show = ti.tab == -1 || (ti.tab == 9) || (detailOpen && ti.tab == detailTab);
        const auto text = ti.text == "FILTER ENV" ? ti.text + (selLayer == 0 ? "  A" : "  B") : ti.text;
        if (show) ayx::gui::drawCaps (g, text, R (ti.r), 10.5f * k, t.textLo, juce::Justification::centredLeft, ui::SemiBold);
    }
}

//==============================================================================
void AyjaxNightEditor::timerCallback()
{
    // Preset-Name
    if (proc.getPresetKey() != lastPresetKey || presetButton.getButtonText() != proc.getPresetName())
    {
        lastPresetKey = proc.getPresetKey();
        presetButton.setButtonText (proc.getPresetName());
        tableCache = proc.getMacroTable();
        background.invalidatePanels();
    }
    if (++tableRefresh >= 15) { tableRefresh = 0; tableCache = proc.getMacroTable(); }

    // Engine-Wechsel (auch durch Automation / Preset)
    for (int L = 0; L < 2; ++L)
    {
        const int e = juce::roundToInt (proc.getParamReal (lp (L, AEngine)));
        if (e != lastEngine[static_cast<size_t> (L)]) { lastEngine[static_cast<size_t> (L)] = e; updateVisibility(); }
    }

    // Auswahl-Chips (IDEA) mit ihren Parametern abgleichen
    for (auto* group : { &styleChips, &densityChips, &barChips })
        for (auto* c : *group)
            c->setToggleState (juce::roundToInt (proc.getParamReal (c->getProperties()["param"])) == static_cast<int> (c->getProperties()["choice"]), juce::dontSendNotification);
    ideaPlay->setToggleState (proc.isIdeaPlaying(), juce::dontSendNotification);
    ideaPlay->setButtonText (proc.isIdeaPlaying() ? "STOP" : "PLAY");
    ideaView.setPattern (proc.getIdea());
    ideaView.setPosition (proc.ideaPosition());

    // Tastatur: Skala neu zeichnen, wenn sie sich ändert
    const int sig = (proc.getParamReal (ScaleOn) > 0.5f ? 1000 : 0) + juce::roundToInt (proc.getParamReal (ScaleRoot)) * 16 + juce::roundToInt (proc.getParamReal (ScaleType));
    if (sig != lastScaleSig) { lastScaleSig = sig; keyboard.repaint(); }

    // MIDI Learn: wartender Regler zeigt "LEARN"
    const int learn = proc.getLearnTarget();
    if (learn != lastLearn)
    {
        lastLearn = learn;
        for (auto& list : knobsFor) for (auto* kb : list) kb->setLearning (learn >= 0 && static_cast<int> (kb->getProperties()["param"]) == learn);
    }

    // Punkte an den Reglern: wohin die Makros sie gerade schieben
    for (int i = Motion + 1; i < Count; ++i)
    {
        auto& list = knobsFor[static_cast<size_t> (i)];
        if (list.empty()) continue;
        bool targeted = false;
        for (int e = 0; e < tableCache.count && ! targeted; ++e) targeted = tableCache.entries[static_cast<size_t> (e)].target == i;
        for (auto* kb : list)
        {
            if (! kb->isVisible()) continue;
            if (targeted)
            {
                const float eff = proc.effectiveNorm (i);
                const float own = static_cast<float> (kb->valueToProportionOfLength (kb->getValue()));
                kb->setDot (std::abs (eff - own) > 0.004f ? eff : -1.f);
            }
            else kb->setDot (-1.f);
        }
    }

    // Hintergrund: Pegel, Makros, gespielte Töne
    const float pl = proc.takePeak (0), pr = proc.takePeak (1);
    meter.setLevel (pl, pr);
    for (int n = 24; n < 109; ++n)
    {
        const bool down = proc.keyboardState.isNoteOnForChannels (0xffff, n);
        if (down && ! lastDown[static_cast<size_t> (n)]) background.pulse ((static_cast<float> (n) - 36.f) / 60.f, 0.9f);
        lastDown[static_cast<size_t> (n)] = down;
    }
    background.advance (std::max (pl, pr), proc.getParamReal (Mood) * 0.01f, proc.getParamReal (Space) * 0.01f,
                        proc.getParamReal (Grit) * 0.01f, proc.getParamReal (Motion) * 0.01f);
}

bool AyjaxNightEditor::keyPressed (const juce::KeyPress& key)
{
    if (entry != nullptr) return false;
    if (key == juce::KeyPress::leftKey)  { proc.stepPreset (-1); return true; }
    if (key == juce::KeyPress::rightKey) { proc.stepPreset (1); return true; }
    if (key == juce::KeyPress::escapeKey && browserOpen) { setBrowserOpen (false); return true; }
    return false;
}

//==============================================================================
void AyjaxNightEditor::showKnobMenu (Knob& kb)
{
    const int param = kb.getProperties()["param"];
    const int cc = proc.ccForParam (param);
    juce::PopupMenu m;
    m.addItem (1, "Reset to default");
    m.addSeparator();
    if (proc.getLearnTarget() == param) m.addItem (3, "Cancel MIDI Learn");
    else m.addItem (2, "MIDI Learn");
    if (cc >= 0) m.addItem (4, "Forget MIDI (CC " + juce::String (cc) + ")");
    m.setLookAndFeel (&lnf);
    juce::Component::SafePointer<Knob> sp (&kb);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&kb), [this, sp, param] (int r)
    {
        if (sp == nullptr) return;
        if (r == 1) sp->resetToDefault();
        else if (r == 2) proc.startMidiLearn (param);
        else if (r == 3) proc.cancelMidiLearn();
        else if (r == 4) proc.forgetMidi (param);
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

void AyjaxNightEditor::dragIdea()
{
    const auto f = proc.ideaDragFile();
    if (f.existsAsFile())
        performExternalDragDropOfFiles ({ f.getFullPathName() }, false, &ideaView);
}

void AyjaxNightEditor::saveIdea()
{
    const auto start = PresetLibrary::userRoot().getParentDirectory().getChildFile ("MIDI").getChildFile (proc.ideaDragFile().getFileName());
    chooser = std::make_unique<juce::FileChooser> ("Save melody as MIDI", start, "*.mid");
    juce::Component::SafePointer<AyjaxNightEditor> sp (this);
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting,
                          [sp] (const juce::FileChooser& fc)
                          {
                              if (sp == nullptr) return;
                              auto f = fc.getResult();
                              if (f == juce::File()) return;
                              if (! f.hasFileExtension ("mid")) f = f.withFileExtension ("mid");
                              sp->proc.writeIdeaMidi (f);
                          });
}

void AyjaxNightEditor::showTextEntry (Knob& kb)
{
    entry = std::make_unique<juce::TextEditor>();
    entryKnob = &kb;
    auto& e = *entry;
    ui::styleField (e, lnf.tk(), k);
    e.setJustification (juce::Justification::centred);
    e.setFont (ui::value (12.f * k));
    e.setText (kb.parameter().getCurrentValueAsText(), false);
    e.selectAll();
    const auto b = kb.getBounds();
    const int h = juce::roundToInt (22.f * k);
    e.setBounds (b.getX() - juce::roundToInt (8.f * k), b.getBottom() - h, b.getWidth() + juce::roundToInt (16.f * k), h);
    addAndMakeVisible (e);
    e.grabKeyboardFocus();

    auto close = [this]
    {
        juce::Component::SafePointer<AyjaxNightEditor> sp (this);
        juce::MessageManager::callAsync ([sp]
        {
            if (auto* ed = sp.getComponent()) { ed->entry.reset(); ed->entryKnob = nullptr; }
        });
    };
    e.onReturnKey = [this, close]
    {
        if (entry != nullptr && entryKnob != nullptr)
        {
            auto& prm = entryKnob->parameter();
            const float v = prm.getValueForText (entry->getText());
            prm.beginChangeGesture();
            prm.setValueNotifyingHost (juce::jlimit (0.f, 1.f, v));
            prm.endChangeGesture();
        }
        close();
    };
    e.onEscapeKey = close;
    e.onFocusLost = close;
}

juce::String AyjaxNightEditor::layoutReportForTests() const
{
    // Prüft: nichts ragt aus dem Fenster, sichtbare Regler überlappen sich nicht
    juce::String problems;
    std::vector<juce::Component*> vis;
    for (auto* c : getChildren())
        if (c->isVisible() && c != &background && c != &browser) vis.push_back (c);
    for (auto* c : vis)
        if (! getLocalBounds().contains (c->getBounds())) problems << "outside: " << c->getName() << c->getBounds().toString() << "; ";
    for (size_t i = 0; i < vis.size(); ++i)
        for (size_t j = i + 1; j < vis.size(); ++j)
            if (vis[i]->getBounds().intersects (vis[j]->getBounds()))
            {
                auto* a = dynamic_cast<Knob*> (vis[i]);
                auto* b = dynamic_cast<Knob*> (vis[j]);
                problems << "overlap: " << (a != nullptr ? a->getLabel() : vis[i]->getName()) << vis[i]->getBounds().toString()
                         << " / " << (b != nullptr ? b->getLabel() : vis[j]->getName()) << vis[j]->getBounds().toString() << "; ";
            }
    return problems;
}
