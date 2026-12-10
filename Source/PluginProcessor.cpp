#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace ayx;

namespace
{
    const juce::Identifier stateType { "AyjaxNightState" };
    const juce::Identifier stateVersionProp { "stateVersion" };
    const juce::Identifier presetProp { "preset" }, presetCatProp { "presetCategory" }, presetKeyProp { "presetKey" };
    const juce::Identifier srcProp[2] { "sourceA", "sourceB" };
    const juce::Identifier macrosType { "MACROS" }, midiMapType { "MIDIMAP" }, ideaType { "IDEA" };    // IDEA: nur noch zum Aufräumen alter Zustände (Version 3)
    // Der neue IDEA-Generator (ab Version 8) speichert unter IdeaSession::treeType ("IDEAGEN").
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

    // Startklang: das erste Werkspreset, dazu eine erste Idee (IDEA)
    if (PresetLibrary::factory().size() > 0) applyFactoryPreset (0);
    for (auto& b : previewMidi) b.ensureSize (8192);
    publishIdea();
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
    arp.prepare (sampleRate);
    keyboardState.reset();
    monoScratch.assign (static_cast<size_t> (std::max (512, samplesPerBlock)), 0.f);
    for (auto* b : { &combined, &processed, &arped, &midiPart }) b->ensureSize (16384);
    setLatencySamples (juce::roundToInt (synth.latencySamples()));

    // IDEA-Vorschau: eigene Synths (gleiche Latenz wie der Hauptklang), Puffer vorab anlegen
    for (auto& ps : *previewSynth) ps.prepare (sampleRate, samplesPerBlock);
    ideaSeq.prepare();
    soundIdNow.fill (-1);
    pvL.assign (static_cast<size_t> (std::max (512, samplesPerBlock)), 0.f);
    pvR.assign (pvL.size(), 0.f);
    for (auto& b : previewMidi) b.ensureSize (8192);
    previewTail = 0;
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
            hostTempo.store (pos->getBpm().hasValue(), std::memory_order_relaxed);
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

    combined.clear();
    combined.addEvents (midi, 0, n, 0);

    // Spielhilfen: Scale Lock, Akkorde, Strum, Humanize
    music::NoteProcessor::Settings ns;
    ns.scaleOn = raw[params::ScaleOn]->load() > 0.5f;
    ns.root = juce::roundToInt (raw[params::ScaleRoot]->load());
    ns.scaleType = juce::roundToInt (raw[params::ScaleType]->load());
    ns.chord = juce::roundToInt (raw[params::ChordType]->load());
    ns.strumMs = raw[params::Strum]->load();
    ns.humanize = raw[params::Humanize]->load() * 0.01f;
    noteProc.process (combined, processed, n, ns);

    // ARP: gehaltene Noten nacheinander im Takt
    {
        music::Arpeggiator::Settings as;
        as.on = raw[params::ArpOn]->load() > 0.5f;
        as.mode = juce::roundToInt (raw[params::ArpMode]->load());
        as.stepBeats = static_cast<double> (params::divBeats (juce::roundToInt (raw[params::ArpDiv]->load())));
        as.octaves = juce::roundToInt (raw[params::ArpOct]->load());
        as.gate = raw[params::ArpGate]->load() * 0.01f;
        as.bpm = host.bpm;
        as.hostSync = host.playing && host.hasPpq;
        as.ppq = host.ppq;
        arp.process (processed, arped, n, as);
    }

    // Makros
    (void) macroSlot.tryRead (audioTable);
    for (size_t i = 0; i < norm.size(); ++i)
        norm[i] = prm[i]->convertTo0to1 (raw[i]->load (std::memory_order_relaxed));
    float macro[NumMacros] = { norm[params::Mood], norm[params::Space], norm[params::Grit], norm[params::Motion] };
    macro[MacroMood] += (1.f - macro[MacroMood]) * std::min (1.f, modWheel + 0.35f * pressure);
    for (int m = 0; m < NumMacros; ++m) effMacro[static_cast<size_t> (m)].store (macro[m], std::memory_order_relaxed);
    audioTable.apply (macro, norm.data());
    for (size_t i = 0; i < norm.size(); ++i) effNorm[i].store (norm[i], std::memory_order_relaxed);

    // Preset-Wechsel: erst ausblenden, dann (Message-Thread) umschalten, dann einblenden
    switch (presetPhase.load())
    {
        case 1: synth.fadeOut(); if (synth.isFadedOut()) presetPhase = 2; break;
        case 3: synth.fadeIn (true); noteProc.reset(); arp.reset(); presetPhase = 0; break;
        default: break;
    }

    const int outs = getTotalNumOutputChannels();
    float* l = buffer.getWritePointer (0);
    float* r = outs > 1 ? buffer.getWritePointer (1) : nullptr;

    if (r != nullptr)
        synth.process (l, r, n, arped, norm.data(), host);
    else
    {
        const int cap = static_cast<int> (monoScratch.size());
        for (int pos = 0; pos < n; pos += cap)
        {
            const int len = std::min (cap, n - pos);
            midiPart.clear();
            midiPart.addEvents (arped, pos, len, -pos);
            synth.process (l + pos, monoScratch.data(), len, midiPart, norm.data(), host);
            for (int i = 0; i < len; ++i) l[pos + i] = 0.5f * (l[pos + i] + monoScratch[static_cast<size_t> (i)]);
        }
    }

    renderPreview (buffer, n, host);

    for (int ch = 2; ch < outs; ++ch) buffer.clear (ch, 0, n);
    midi.clear();
}

//==============================================================================
// IDEA-Vorschau
void AyjaxNightProcessor::renderPreview (juce::AudioBuffer<float>& buffer, int n, const HostInfo& host) noexcept
{
    (void) previewSounds.fetch();
    const auto& snd = previewSounds.front();
    auto& synths = *previewSynth;
    for (size_t t = 0; t < synths.size(); ++t)
        if (snd.id[t] != soundIdNow[t]) { soundIdNow[t] = snd.id[t]; synths[t].reset(); }

    std::array<juce::MidiBuffer*, idea::numTracks> outs { &previewMidi[0], &previewMidi[1], &previewMidi[2] };
    for (auto* b : outs) b->clear();
    idea::Transport tr;
    tr.sampleRate = getSampleRate();
    tr.bpm = host.bpm;
    tr.hostPlaying = host.playing && host.hasPpq;
    tr.ppq = host.ppq;
    ideaSeq.process (tr, n, outs);

    bool any = ideaSeq.isRunning();
    for (auto* b : outs) any = any || ! b->isEmpty();
    if (any) previewTail = juce::roundToInt (getSampleRate() * 4.0);
    if (previewTail <= 0) return;
    previewTail -= n;

    const int outs2 = getTotalNumOutputChannels();
    float* l = buffer.getWritePointer (0);
    float* r = outs2 > 1 ? buffer.getWritePointer (1) : nullptr;
    const int cap = static_cast<int> (pvL.size());
    for (size_t t = 0; t < synths.size(); ++t)
    {
        const float* targets = snd.useCurrent[t] ? norm.data() : snd.norm[t].data();
        for (int pos = 0; pos < n; pos += cap)
        {
            const int len = std::min (cap, n - pos);
            midiPart.clear();
            midiPart.addEvents (previewMidi[t], pos, len, -pos);
            synths[t].process (pvL.data(), pvR.data(), len, midiPart, targets, host);
            const float g = snd.gain;
            if (r != nullptr)
                for (int i = 0; i < len; ++i) { l[pos + i] += g * pvL[static_cast<size_t> (i)]; r[pos + i] += g * pvR[static_cast<size_t> (i)]; }
            else
                for (int i = 0; i < len; ++i) l[pos + i] += 0.5f * g * (pvL[static_cast<size_t> (i)] + pvR[static_cast<size_t> (i)]);
        }
    }
}

int AyjaxNightProcessor::previewVoices() const noexcept
{
    int v = 0;
    for (const auto& s : *previewSynth) v += s.voicesPlaying.load();
    return v;
}

juce::StringArray AyjaxNightProcessor::ideaSoundChoices (int track)
{
    juce::StringArray cats;
    if (track == idea::TrackChords) cats = { "Keys", "Pads" };
    else if (track == idea::TrackMelody) cats = { "Plucks", "Leads", "Keys" };
    else cats = { "Bass" };
    juce::StringArray out;
    for (const auto& c : cats)
        for (const auto& p : PresetLibrary::factory())
            if (p.category == c) out.add (p.name);
    return out;
}

bool AyjaxNightProcessor::soundNorm (const juce::String& name, int track, std::array<float, params::Count>& out) const
{
    const int idx = PresetLibrary::indexOf (name);
    if (name.isEmpty() || idx < 0) return false;
    const auto& p = PresetLibrary::factory().getReference (idx);
    for (size_t i = 0; i < out.size(); ++i) out[i] = prm[i]->convertTo0to1 (p.values[i]);
    float macro[NumMacros] = { out[params::Mood], out[params::Space], out[params::Grit], out[params::Motion] };
    p.macros.apply (macro, out.data());
    auto setReal = [this, &out] (int i, float v) { out[static_cast<size_t> (i)] = prm[static_cast<size_t> (i)]->convertTo0to1 (v); };
    setReal (params::AtmosLevel, 0.f);                      // keine Geräusch-Ebene in der Vorschau
    if (track == idea::TrackBass)
    {
        // Bass: einstimmig mit Legato, damit die Slides gleiten
        setReal (params::PolyMode, 1.f);
        setReal (params::Legato, 1.f);
        if (p.values[params::Glide] < 60.f) setReal (params::Glide, 70.f);
    }
    return true;
}

void AyjaxNightProcessor::publishIdea (bool pattern, bool sounds)
{
    const juce::ScopedLock sl (ideaCs);
    ideaSeq.setLoop (idea.loop);
    if (pattern)
    {
        auto& pat = ideaSeq.editPattern();
        int count = 0;
        for (int t = 0; t < idea::TrackCount; ++t)
        {
            if (idea.trackOptions (t).mute) continue;
            for (const auto& nt : idea.renderTrack (t))
            {
                if (count >= idea::maxPlayNotes) break;
                auto& pn = pat.notes[static_cast<size_t> (count++)];
                pn.start = nt.start;
                pn.end = nt.start + nt.length;
                pn.track = static_cast<std::uint8_t> (t);
                pn.pitch = static_cast<std::uint8_t> (juce::jlimit (0, 127, nt.pitch));
                pn.velocity = static_cast<std::uint8_t> (juce::jlimit (1, 127, nt.velocity));
            }
        }
        std::stable_sort (pat.notes.begin(), pat.notes.begin() + count, [] (const idea::PlayNote& a, const idea::PlayNote& b) { return a.start < b.start; });
        pat.count = count;
        pat.length = idea.idea().totalTicks();
        ideaSeq.publishPattern();
    }
    if (! sounds) return;

    auto& snd = previewSounds.back();
    for (int t = 0; t < idea::TrackCount; ++t)
    {
        const auto& name = idea.trackOptions (t).sound;
        const bool ok = soundNorm (name, t, snd.norm[static_cast<size_t> (t)]);
        snd.useCurrent[static_cast<size_t> (t)] = ! ok;
        snd.id[static_cast<size_t> (t)] = ok ? (name.hashCode() & 0x7fffffff) : 0;
    }
    snd.gain = juce::jlimit (0.f, 1.25f, static_cast<float> (idea.level) / 100.f);
    previewSounds.publish();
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
        // Spielhilfen und Tempo gehören zum Song, nicht zum Klang: bleiben beim Preset-Wechsel stehen
        if (! params::isSoundParam (d.index)) continue;
        auto* pp = prm[static_cast<size_t> (d.index)];
        const float target = pp->convertTo0to1 (p.values[static_cast<size_t> (d.index)]);
        if (std::abs (pp->getValue() - target) < 1.0e-7f) continue;
        pp->beginChangeGesture();
        pp->setValueNotifyingHost (target);
        pp->endChangeGesture();
    }
    macroSlot.publish (p.macros);
    setPresetIdentity (p.name, p.category, key);
    updateLayerSources (p.values);
}

void AyjaxNightProcessor::updateLayerSources (const std::array<float, params::Count>& values)
{
    // Name des Klangs auf A/B: aus der Bibliothek, sonst "<Preset> (own)" = eigener Klang des Presets
    for (int L = 0; L < 2; ++L)
    {
        const int i = SourceLibrary::match (values, L);
        layerSource[static_cast<size_t> (L)] = i >= 0 ? SourceLibrary::all().getReference (i).name : presetName + " (own)";
    }
}

void AyjaxNightProcessor::applySource (int layer, int sourceIndex, bool immediate)
{
    const auto& lib = SourceLibrary::all();
    if (sourceIndex < 0 || sourceIndex >= lib.size() || layer < 0 || layer > 1) return;
    Preset p;
    p.name = presetName;
    p.category = presetCategory;
    p.macros = getMacroTable();
    for (const auto& d : params::defs()) p.values[static_cast<size_t> (d.index)] = getParamReal (d.index);
    SourceLibrary::applyTo (lib.getReference (sourceIndex), p.values, layer);
    if (immediate) applyPreset (p, presetKey);
    else requestPreset (p, presetKey);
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
//==============================================================================
juce::ValueTree AyjaxNightProcessor::saveState()
{
    auto s = apvts.copyState();
    for (int i = s.getNumChildren(); --i >= 0;)
    {
        const auto t = s.getChild (i).getType();
        if (t == macrosType || t == midiMapType || t == ideaType || t == idea::IdeaSession::treeType) s.removeChild (i, nullptr);
    }
    {
        const juce::ScopedLock sl (ideaCs);
        s.appendChild (idea.toTree(), nullptr);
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
    s.setProperty (stateVersionProp, params::stateVersion, nullptr);
    s.setProperty (presetProp, presetName, nullptr);
    s.setProperty (presetCatProp, presetCategory, nullptr);
    s.setProperty (presetKeyProp, presetKey, nullptr);
    for (int L = 0; L < 2; ++L) s.setProperty (srcProp[L], layerSource[static_cast<size_t> (L)], nullptr);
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
    // MIDI-Zuordnungen: ab Version 3. Die IDEA-Melodie aus Version 3 gibt es nicht mehr - wird verworfen.
    // IDEA-Generator: ab Version 8. Ältere Projekte haben keinen -> die aktuelle Idee bleibt, wie sie ist.
    MacroTable table = MacroTable::defaults();
    juce::ValueTree midiMap, ideaTree;
    for (int i = s.getNumChildren(); --i >= 0;)
    {
        const auto c = s.getChild (i);
        if (c.hasType (macrosType)) { table = MacroTable::fromTree (c); s.removeChild (i, nullptr); }
        else if (c.hasType (midiMapType)) { midiMap = c.createCopy(); s.removeChild (i, nullptr); }
        else if (c.hasType (ideaType)) s.removeChild (i, nullptr);
        else if (c.hasType (idea::IdeaSession::treeType)) { ideaTree = c.createCopy(); s.removeChild (i, nullptr); }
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
    {
        std::array<float, params::Count> now {};
        for (const auto& d : params::defs()) now[static_cast<size_t> (d.index)] = getParamReal (d.index);
        updateLayerSources (now);
        for (int L = 0; L < 2; ++L)
            if (s.hasProperty (srcProp[L]) && SourceLibrary::match (now, L) < 0)
                layerSource[static_cast<size_t> (L)] = s.getProperty (srcProp[L]).toString();
    }

    for (auto& c : ccMap) c = -1;
    if (midiMap.isValid())
        for (const auto& e : midiMap)
        {
            const int idx = params::indexOf (e.getProperty ("param").toString());
            if (idx >= 0) setCcMapping (static_cast<int> (e.getProperty ("cc", -1)), idx);
        }

    if (ideaTree.isValid())
    {
        {
            const juce::ScopedLock sl (ideaCs);
            idea.fromTree (ideaTree);
        }
        publishIdea();
    }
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
