#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace ayx;

namespace
{
    const juce::Identifier stateType { "AyjaxNightState" };
    const juce::Identifier stateVersionProp { "stateVersion" };
    const juce::Identifier presetProp { "preset" }, presetCatProp { "presetCategory" }, presetKeyProp { "presetKey" };
    const juce::Identifier macrosType { "MACROS" }, midiMapType { "MIDIMAP" }, ideaType { "IDEA" };
}

AyjaxNightProcessor::AyjaxNightProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, stateType, params::createLayout())
{
    for (const auto& d : params::defs())
    {
        const auto i = static_cast<size_t> (d.index);
        prm[i] = apvts.getParameter (d.id);
        raw[i] = apvts.getRawParameterValue (d.id);
        jassert (prm[i] != nullptr && raw[i] != nullptr);
        effNorm[i] = prm[i]->getValue();
    }
    for (auto& c : ccMap) c = -1;
    audioTable = MacroTable::defaults();
    apvts.state.setProperty (stateVersionProp, params::stateVersion, nullptr);

    // Startklang: das erste Werkspreset, dazu eine erste Melodie-Idee
    if (PresetLibrary::factory().size() > 0) applyFactoryPreset (0);
    newIdea();
    startTimerHz (60);
}

AyjaxNightProcessor::~AyjaxNightProcessor() { stopTimer(); }

bool AyjaxNightProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    if (layouts.getMainInputChannelSet() != juce::AudioChannelSet::disabled() && ! layouts.inputBuses.isEmpty()) return false;
    const auto out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

void AyjaxNightProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    synth.prepare (sampleRate, samplesPerBlock);
    noteProc.prepare (sampleRate);
    ideaPlayer.prepare (sampleRate);
    keyboardState.reset();
    monoScratch.assign (static_cast<size_t> (std::max (512, samplesPerBlock)), 0.f);
    for (auto* b : { &combined, &processed, &midiPart }) b->ensureSize (16384);
    setLatencySamples (juce::roundToInt (synth.latencySamples()));
}

ayx::HostInfo AyjaxNightProcessor::readHost() noexcept
{
    HostInfo h;
    h.bpm = static_cast<double> (raw[params::Bpm]->load (std::memory_order_relaxed));
    if (auto* ph = getPlayHead())
        if (const auto pos = ph->getPosition())
        {
            if (const auto bpm = pos->getBpm()) if (*bpm > 1.0) h.bpm = *bpm;
            h.playing = pos->getIsPlaying();
            if (const auto ppq = pos->getPpqPosition()) { h.hasPpq = true; h.ppq = *ppq; }
        }
    lastBpm = h.bpm;
    return h;
}

void AyjaxNightProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const auto host = readHost();

    // Bildschirm-Tastatur (Standalone) mischt ihre Noten dazu
    keyboardState.processNextMidiBuffer (midi, 0, n, true);

    // Regler-CCs: MIDI Learn, gelernte Zuordnungen, Modulationsrad -> MOOD, Aftertouch
    for (const auto m : midi)
    {
        const auto msg = m.getMessage();
        if (msg.isController())
        {
            const int cc = msg.getControllerNumber();
            if (cc == 64 || cc >= 120) continue;          // Pedal und Modus-Nachrichten nie umbelegen
            if (const int target = learnTarget.load(); target >= 0)
            {
                setCcMapping (cc, target);
                learnTarget = -1;
            }
            const int mapped = ccMap[static_cast<size_t> (cc)].load (std::memory_order_relaxed);
            if (mapped >= 0)
                prm[static_cast<size_t> (mapped)]->setValueNotifyingHost (static_cast<float> (msg.getControllerValue()) / 127.f);
            else if (cc == 1)
                modWheel = static_cast<float> (msg.getControllerValue()) / 127.f;
        }
        else if (msg.isChannelPressure()) pressure = static_cast<float> (msg.getChannelPressureValue()) / 127.f;
        else if (msg.isAftertouch()) pressure = static_cast<float> (msg.getAfterTouchValue()) / 127.f;
    }

    // IDEA vorspielen: erzeugte Noten kommen zu den gespielten dazu
    combined.clear();
    combined.addEvents (midi, 0, n, 0);
    (void) ideaSlot.tryRead (audioIdea);
    ideaPlayer.process (combined, n, ideaPlaying.load (std::memory_order_relaxed), host.bpm, host.playing, host.hasPpq, host.ppq, audioIdea);

    // Spielhilfen: Scale Lock, Akkorde, Strum, Humanize
    music::NoteProcessor::Settings ns;
    ns.scaleOn = raw[params::ScaleOn]->load() > 0.5f;
    ns.root = juce::roundToInt (raw[params::ScaleRoot]->load());
    ns.scaleType = juce::roundToInt (raw[params::ScaleType]->load());
    ns.chord = juce::roundToInt (raw[params::ChordType]->load());
    ns.strumMs = raw[params::Strum]->load();
    ns.humanize = raw[params::Humanize]->load() * 0.01f;
    noteProc.process (combined, processed, n, ns);

    // Makros
    (void) macroSlot.tryRead (audioTable);
    for (size_t i = 0; i < norm.size(); ++i)
        norm[i] = prm[i]->convertTo0to1 (raw[i]->load (std::memory_order_relaxed));
    float macro[NumMacros] = { norm[params::Mood], norm[params::Space], norm[params::Grit], norm[params::Motion] };
    macro[MacroMood] += (1.f - macro[MacroMood]) * std::min (1.f, modWheel + 0.35f * pressure);
    audioTable.apply (macro, norm.data());
    for (size_t i = 0; i < norm.size(); ++i) effNorm[i].store (norm[i], std::memory_order_relaxed);

    // Preset-Wechsel: erst ausblenden, dann (Message-Thread) umschalten, dann einblenden
    switch (presetPhase.load())
    {
        case 1: synth.fadeOut(); if (synth.isFadedOut()) presetPhase = 2; break;
        case 3: synth.fadeIn (true); noteProc.reset(); presetPhase = 0; break;
        default: break;
    }

    const int outs = getTotalNumOutputChannels();
    float* l = buffer.getWritePointer (0);
    float* r = outs > 1 ? buffer.getWritePointer (1) : nullptr;

    if (r != nullptr)
        synth.process (l, r, n, processed, norm.data(), host);
    else
    {
        const int cap = static_cast<int> (monoScratch.size());
        for (int pos = 0; pos < n; pos += cap)
        {
            const int len = std::min (cap, n - pos);
            midiPart.clear();
            midiPart.addEvents (processed, pos, len, -pos);
            synth.process (l + pos, monoScratch.data(), len, midiPart, norm.data(), host);
            for (int i = 0; i < len; ++i) l[pos + i] = 0.5f * (l[pos + i] + monoScratch[static_cast<size_t> (i)]);
        }
    }

    for (int ch = 2; ch < outs; ++ch) buffer.clear (ch, 0, n);
    midi.clear();
}

//==============================================================================
void AyjaxNightProcessor::timerCallback()
{
    // Preset-Wechsel: ausgeblendet -> Werte setzen -> einblenden. Läuft kein Audio, nach kurzer Zeit direkt umschalten.
    const int phase = presetPhase.load();
    if (phase == 1 || phase == 2)
    {
        if (phase == 2 || ++pendingWait > 9)
        {
            applyPreset (pendingPreset, pendingKey);
            presetPhase = phase == 2 ? 3 : 0;
            if (phase != 2) synth.fadeIn (false);
        }
    }
}

void AyjaxNightProcessor::setParamReal (int index, float value)
{
    auto* p = prm[static_cast<size_t> (index)];
    p->setValueNotifyingHost (p->convertTo0to1 (value));
}

float AyjaxNightProcessor::getParamReal (int index) const
{
    return raw[static_cast<size_t> (index)]->load();
}

void AyjaxNightProcessor::setPresetIdentity (const juce::String& name, const juce::String& category, const juce::String& key)
{
    presetName = name;
    presetCategory = category;
    presetKey = key;
}

void AyjaxNightProcessor::applyPreset (const Preset& p, const juce::String& key)
{
    for (const auto& d : params::defs())
    {
        // Spielhilfen, IDEA-Einstellungen und Tempo gehören zum Song, nicht zum Klang: bleiben beim Preset-Wechsel stehen
        if (d.index >= params::ScaleOn) continue;
        auto* pp = prm[static_cast<size_t> (d.index)];
        const float target = pp->convertTo0to1 (p.values[static_cast<size_t> (d.index)]);
        if (std::abs (pp->getValue() - target) < 1.0e-7f) continue;
        pp->beginChangeGesture();
        pp->setValueNotifyingHost (target);
        pp->endChangeGesture();
    }
    macroSlot.publish (p.macros);
    setPresetIdentity (p.name, p.category, key);
}

void AyjaxNightProcessor::requestPreset (const Preset& p, const juce::String& key)
{
    pendingPreset = p;
    pendingKey = key;
    pendingWait = 0;
    presetPhase = 1;
}

void AyjaxNightProcessor::applyFactoryPreset (int index)
{
    const auto& list = PresetLibrary::factory();
    if (! juce::isPositiveAndBelow (index, list.size())) return;
    applyPreset (list.getReference (index), "factory:" + list.getReference (index).name);
}

void AyjaxNightProcessor::stepPreset (int delta)
{
    const auto all = PresetLibrary::all();
    if (all.isEmpty()) return;
    int cur = -1;
    for (int i = 0; i < all.size(); ++i) if (all.getReference (i).key() == presetKey) cur = i;
    const int next = cur < 0 ? 0 : ((cur + delta) % all.size() + all.size()) % all.size();
    Preset p;
    if (PresetLibrary::load (all.getReference (next), p)) requestPreset (p, all.getReference (next).key());
}

Preset AyjaxNightProcessor::capturePreset (const juce::String& name, const juce::String& category) const
{
    Preset p;
    p.name = name;
    p.category = category;
    for (const auto& d : params::defs()) p.values[static_cast<size_t> (d.index)] = getParamReal (d.index);
    p.macros = macroSlot.read();
    return p;
}

//==============================================================================
int AyjaxNightProcessor::ccForParam (int paramIndex) const noexcept
{
    for (int cc = 0; cc < 128; ++cc) if (ccMap[static_cast<size_t> (cc)].load() == paramIndex) return cc;
    return -1;
}

void AyjaxNightProcessor::forgetMidi (int paramIndex) noexcept
{
    for (auto& c : ccMap) if (c.load() == paramIndex) c = -1;
}

void AyjaxNightProcessor::setCcMapping (int cc, int paramIndex) noexcept
{
    if (cc < 0 || cc > 127) return;
    forgetMidi (paramIndex);                 // ein Regler hört auf genau einen CC
    ccMap[static_cast<size_t> (cc)] = paramIndex;
}

//==============================================================================
void AyjaxNightProcessor::newIdea()
{
    music::IdeaSettings s;
    s.root = juce::roundToInt (getParamReal (params::ScaleRoot));
    s.scaleType = juce::roundToInt (getParamReal (params::ScaleType));
    s.bars = getParamReal (params::IdeaBars) > 0.5f ? 4 : 2;
    s.density = juce::roundToInt (getParamReal (params::IdeaDensity));
    s.style = juce::roundToInt (getParamReal (params::IdeaStyle));
    s.seed = ++ideaSeed * 7919u + static_cast<std::uint32_t> (juce::Time::getMillisecondCounter());
    setIdea (music::generateIdea (s));
}

void AyjaxNightProcessor::rerollIdea (bool keepRhythm, bool keepNotes)
{
    if (keepRhythm && keepNotes) return;
    music::IdeaSettings s;
    s.root = juce::roundToInt (getParamReal (params::ScaleRoot));
    s.scaleType = juce::roundToInt (getParamReal (params::ScaleType));
    s.bars = idea.bars;
    s.density = juce::roundToInt (getParamReal (params::IdeaDensity));
    s.style = juce::roundToInt (getParamReal (params::IdeaStyle));
    s.seed = ++ideaSeed * 104729u + static_cast<std::uint32_t> (juce::Time::getMillisecondCounter());
    if (keepRhythm) setIdea (music::rerollNotes (idea, s));
    else if (keepNotes) setIdea (music::rerollRhythm (idea, s));
    else { s.bars = getParamReal (params::IdeaBars) > 0.5f ? 4 : 2; setIdea (music::generateIdea (s)); }
}

void AyjaxNightProcessor::setIdea (const music::IdeaPattern& p)
{
    idea = p;
    ideaSlot.publish (p);
}

juce::File AyjaxNightProcessor::writeIdeaMidi (const juce::File& target) const
{
    auto mf = music::toMidiFile (idea, currentBpm());
    target.getParentDirectory().createDirectory();
    target.deleteFile();
    if (auto os = target.createOutputStream()) { mf.writeTo (*os); os->flush(); }
    return target;
}

juce::File AyjaxNightProcessor::ideaDragFile() const
{
    const auto root = PresetLibrary::userRoot().getParentDirectory().getChildFile ("MIDI");
    const juce::String key = params::noteNames()[juce::roundToInt (getParamReal (params::ScaleRoot))].replace ("#", "s");
    const juce::String scale = params::scaleNames()[juce::roundToInt (getParamReal (params::ScaleType))].replace (" ", "_").toLowerCase();
    const auto name = "AYJAX_NIGHT_idea_" + key + "_" + scale + "_" + juce::String (juce::roundToInt (currentBpm())) + "bpm.mid";
    return writeIdeaMidi (root.getChildFile (name));
}

//==============================================================================
juce::ValueTree AyjaxNightProcessor::saveState()
{
    auto s = apvts.copyState();
    for (int i = s.getNumChildren(); --i >= 0;)
    {
        const auto t = s.getChild (i).getType();
        if (t == macrosType || t == midiMapType || t == ideaType) s.removeChild (i, nullptr);
    }
    s.appendChild (macroSlot.read().toTree(), nullptr);
    juce::ValueTree mm (midiMapType);
    for (int cc = 0; cc < 128; ++cc)
        if (const int p = ccMap[static_cast<size_t> (cc)].load(); p >= 0)
        {
            juce::ValueTree e ("CC");
            e.setProperty ("cc", cc, nullptr);
            e.setProperty ("param", params::def (p).id, nullptr);
            mm.appendChild (e, nullptr);
        }
    s.appendChild (mm, nullptr);
    s.appendChild (music::toTree (idea), nullptr);
    s.setProperty (stateVersionProp, params::stateVersion, nullptr);
    s.setProperty (presetProp, presetName, nullptr);
    s.setProperty (presetCatProp, presetCategory, nullptr);
    s.setProperty (presetKeyProp, presetKey, nullptr);
    return s;
}

void AyjaxNightProcessor::loadState (const juce::ValueTree& in)
{
    if (! in.hasType (stateType)) return;
    auto s = in.createCopy();

    const int ver = s.getProperty (stateVersionProp, 1);
    if (ver > params::stateVersion)
    {
        DBG ("State from a newer version - loading what we know");
    }

    // Makro-Tabelle: ab Version 2 im Zustand; Version 1 (Vorabformat) hatte keine -> Standard-Tabelle.
    // MIDI-Zuordnungen und IDEA: ab Version 3; ältere Zustände -> keine Zuordnung, Idee bleibt.
    MacroTable table = MacroTable::defaults();
    juce::ValueTree midiMap, ideaTree;
    for (int i = s.getNumChildren(); --i >= 0;)
    {
        const auto c = s.getChild (i);
        if (c.hasType (macrosType)) { table = MacroTable::fromTree (c); s.removeChild (i, nullptr); }
        else if (c.hasType (midiMapType)) { midiMap = c.createCopy(); s.removeChild (i, nullptr); }
        else if (c.hasType (ideaType)) { ideaTree = c.createCopy(); s.removeChild (i, nullptr); }
    }

    // Parameter, die im gespeicherten Zustand fehlen (ältere Version), bekommen ihren Standardwert
    for (const auto& d : params::defs())
        if (! s.getChildWithProperty ("id", d.id).isValid())
        {
            juce::ValueTree c ("PARAM");
            c.setProperty ("id", d.id, nullptr);
            c.setProperty ("value", static_cast<double> (d.def), nullptr);
            s.appendChild (c, nullptr);
        }

    presetName = s.getProperty (presetProp, "Init").toString();
    presetCategory = s.getProperty (presetCatProp, "Bells").toString();
    presetKey = s.getProperty (presetKeyProp, "factory:" + presetName).toString();
    s.setProperty (stateVersionProp, params::stateVersion, nullptr);
    apvts.replaceState (s);
    macroSlot.publish (table);

    for (auto& c : ccMap) c = -1;
    if (midiMap.isValid())
        for (const auto& e : midiMap)
        {
            const int idx = params::indexOf (e.getProperty ("param").toString());
            if (idx >= 0) setCcMapping (static_cast<int> (e.getProperty ("cc", -1)), idx);
        }
    if (ideaTree.isValid()) setIdea (music::fromTree (ideaTree));
}

void AyjaxNightProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = saveState().createXml())
        copyXmlToBinary (*xml, destData);
}

void AyjaxNightProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        loadState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* AyjaxNightProcessor::createEditor() { return new AyjaxNightEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new AyjaxNightProcessor(); }
