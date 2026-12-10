#pragma once

#include <array>
#include <atomic>
#include <memory>
#include <vector>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include "Params.h"
#include "Macros.h"
#include "Synth.h"
#include "music/NoteProcessor.h"
#include "music/Arpeggiator.h"
#include "presets/PresetLibrary.h"
#include "presets/SourceLibrary.h"
#include "idea/IdeaSequencer.h"
#include "idea/IdeaSession.h"

class AyjaxNightProcessor final : public juce::AudioProcessor, private juce::Timer
{
public:
    AyjaxNightProcessor();
    ~AyjaxNightProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "AYJAX NIGHT"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 12.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // Zustand als ValueTree (für Tests und Presets)
    juce::ValueTree saveState();
    void loadState (const juce::ValueTree&);

    //==============================================================================
    // Presets (Message-Thread)
    void applyPreset (const ayx::Preset&, const juce::String& key);          // sofort (Tests, Host)
    void requestPreset (const ayx::Preset&, const juce::String& key);        // mit kurzem Aus-/Einblenden (Oberfläche)
    // Klang für Sound A (0) oder B (1) aus der Klang-Bibliothek; Effekte und alles andere bleiben
    void applySource (int layer, int sourceIndex, bool immediate = false);
    juce::String getLayerSource (int layer) const { return layerSource[static_cast<size_t> (juce::jlimit (0, 1, layer))]; }
    int getLayerSourceIndex (int layer) const { return ayx::SourceLibrary::indexOf (getLayerSource (layer)); }
    void applyFactoryPreset (int index);
    void stepPreset (int delta);
    ayx::Preset capturePreset (const juce::String& name, const juce::String& category) const;
    int getPresetIndex() const noexcept { return ayx::PresetLibrary::indexOf (presetName) >= 0 && presetKey.startsWith ("factory:") ? ayx::PresetLibrary::indexOf (presetName) : -1; }
    juce::String getPresetName() const { return presetName; }
    juce::String getPresetCategory() const { return presetCategory; }
    juce::String getPresetKey() const { return presetKey; }
    void setPresetIdentity (const juce::String& name, const juce::String& category, const juce::String& key);
    void runPresetTimerForTests() { timerCallback(); }

    // Makro-Tabelle (Message-Thread)
    void setMacroTable (const ayx::MacroTable& t) { macroSlot.publish (t); }
    ayx::MacroTable getMacroTable() const { return macroSlot.read(); }

    // Wert eines Parameters in echten Einheiten
    void setParamReal (int index, float value);
    float getParamReal (int index) const;

    //==============================================================================
    // MIDI Learn: nächster Regler-CC wird diesem Parameter zugeordnet
    void startMidiLearn (int paramIndex) noexcept { learnTarget = paramIndex; }
    void cancelMidiLearn() noexcept { learnTarget = -1; }
    int getLearnTarget() const noexcept { return learnTarget.load(); }
    int ccForParam (int paramIndex) const noexcept;
    void forgetMidi (int paramIndex) noexcept;
    void setCcMapping (int cc, int paramIndex) noexcept;

    //==============================================================================
    double currentBpm() const noexcept { return lastBpm.load(); }

    // für die Oberfläche: wohin die Makros einen Regler gerade schieben (normiert), Pegel
    float effectiveNorm (int index) const noexcept { return effNorm[static_cast<size_t> (index)].load (std::memory_order_relaxed); }
    float effectiveMacro (int m) const noexcept { return effMacro[static_cast<size_t> (m)].load (std::memory_order_relaxed); }   // mit Modulationsrad
    float takePeak (int ch) noexcept { return (ch == 0 ? synth.peakL : synth.peakR).exchange (0.f); }

    //==============================================================================
    // IDEA (Melodie- und Akkord-Generator). Die Sitzung gehört dem Message-Thread: nur mit ideaLock() anfassen,
    // danach publishIdea() – das reicht die fertigen Töne und Klänge lock-frei an den Audio-Thread weiter.
    ayx::idea::IdeaSession& ideaSession() noexcept { return idea; }
    juce::CriticalSection& ideaLock() noexcept { return ideaCs; }
    void publishIdea (bool pattern = true, bool sounds = true);      // Töne und/oder Klänge der Vorschau neu veröffentlichen
    void setIdeaPlaying (bool on) { ideaSeq.setPlaying (on); }
    bool isIdeaPlayRequested() const noexcept { return ideaSeq.isPlayRequested(); }
    bool isIdeaRunning() const noexcept { return ideaSeq.isRunning(); }
    bool isIdeaFollowingHost() const noexcept { return ideaSeq.isFollowingHost(); }
    double ideaPlayTick() const noexcept { return ideaSeq.playTick(); }
    bool hostHasTempo() const noexcept { return hostTempo.load(); }
    bool isStandaloneApp() const noexcept { return wrapperType == wrapperType_Standalone; }
    int previewVoices() const noexcept;                                  // Tests: klingende Stimmen der Vorschau
    int previewSounding() const noexcept { return ideaSeq.soundingCount(); }
    // Klänge, die eine Spur der Vorschau spielen kann (Werkspresets passender Kategorien)
    static juce::StringArray ideaSoundChoices (int track);

    juce::AudioProcessorValueTreeState apvts;
    juce::MidiKeyboardState keyboardState;
    ayx::Synth synth;

private:
    void timerCallback() override;
    ayx::HostInfo readHost() noexcept;

    std::array<juce::RangedAudioParameter*, ayx::params::Count> prm {};
    std::array<std::atomic<float>*, ayx::params::Count> raw {};
    std::array<std::atomic<float>, ayx::params::Count> effNorm {};
    std::array<float, ayx::params::Count> norm {};
    std::array<std::atomic<float>, ayx::NumMacros> effMacro {};
    ayx::MacroSlot macroSlot;
    ayx::MacroTable audioTable;
    float modWheel = 0.f, pressure = 0.f;

    juce::String presetName { "Init" }, presetCategory { "Bells" }, presetKey;
    std::array<juce::String, 2> layerSource;
    void updateLayerSources (const std::array<float, ayx::params::Count>& values);

    // Preset-Wechsel ohne Knacken: 0 nichts, 1 ausblenden, 2 ausgeblendet (wartet), 3 angewendet (einblenden)
    std::atomic<int> presetPhase { 0 };
    ayx::Preset pendingPreset;
    juce::String pendingKey;
    int pendingWait = 0;

    // MIDI Learn
    std::atomic<int> learnTarget { -1 };
    std::array<std::atomic<int>, 128> ccMap {};

    // Spielhilfen
    ayx::music::NoteProcessor noteProc;
    ayx::music::Arpeggiator arp;
    std::atomic<double> lastBpm { 140.0 };

    juce::MidiBuffer combined, processed, arped, midiPart;

    // IDEA: Sitzung, Sequencer, drei eigene Vorschau-Synths (eigene Stimmen: stören die Host-Noten nie)
    void renderPreview (juce::AudioBuffer<float>&, int numSamples, const ayx::HostInfo&) noexcept;
    bool soundNorm (const juce::String& name, int track, std::array<float, ayx::params::Count>& out) const;
    struct PreviewSounds
    {
        std::array<std::array<float, ayx::params::Count>, ayx::idea::numTracks> norm {};
        std::array<bool, ayx::idea::numTracks> useCurrent {};
        std::array<int, ayx::idea::numTracks> id {};
        float gain = 0.8f;
    };
    ayx::idea::IdeaSession idea;
    juce::CriticalSection ideaCs;
    ayx::idea::IdeaSequencer ideaSeq;
    ayx::idea::TripleBuffer<PreviewSounds> previewSounds;
    std::array<int, ayx::idea::numTracks> soundIdNow {};
    std::unique_ptr<std::array<ayx::Synth, ayx::idea::numTracks>> previewSynth = std::make_unique<std::array<ayx::Synth, ayx::idea::numTracks>>();
    std::array<juce::MidiBuffer, ayx::idea::numTracks> previewMidi;
    std::vector<float> pvL = std::vector<float> (512, 0.f), pvR = std::vector<float> (512, 0.f);
    int previewTail = 0;
    std::atomic<bool> hostTempo { false };
    std::vector<float> monoScratch = std::vector<float> (512, 0.f);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AyjaxNightProcessor)
};
