#pragma once

#include <array>
#include <atomic>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include "Params.h"
#include "Macros.h"
#include "Synth.h"
#include "music/Idea.h"
#include "music/NoteProcessor.h"
#include "presets/PresetLibrary.h"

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
    // IDEA (Message-Thread)
    void newIdea();
    void rerollIdea (bool keepRhythm, bool keepNotes);
    void setIdea (const ayx::music::IdeaPattern&);
    const ayx::music::IdeaPattern& getIdea() const noexcept { return idea; }
    void setIdeaPlaying (bool on) noexcept { ideaPlaying = on; }
    bool isIdeaPlaying() const noexcept { return ideaPlaying.load(); }
    float ideaPosition() const noexcept { return ideaPlayer.position.load(); }
    juce::File writeIdeaMidi (const juce::File& target) const;     // schreibt die MIDI-Datei, gibt sie zurück
    juce::File ideaDragFile() const;                               // Datei für Drag & Drop (Benutzerordner)
    double currentBpm() const noexcept { return lastBpm.load(); }

    // für die Oberfläche: wohin die Makros einen Regler gerade schieben (normiert), Pegel
    float effectiveNorm (int index) const noexcept { return effNorm[static_cast<size_t> (index)].load (std::memory_order_relaxed); }
    float takePeak (int ch) noexcept { return (ch == 0 ? synth.peakL : synth.peakR).exchange (0.f); }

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
    ayx::MacroSlot macroSlot;
    ayx::MacroTable audioTable;
    float modWheel = 0.f, pressure = 0.f;

    juce::String presetName { "Init" }, presetCategory { "Bells" }, presetKey;

    // Preset-Wechsel ohne Knacken: 0 nichts, 1 ausblenden, 2 ausgeblendet (wartet), 3 angewendet (einblenden)
    std::atomic<int> presetPhase { 0 };
    ayx::Preset pendingPreset;
    juce::String pendingKey;
    int pendingWait = 0;

    // MIDI Learn
    std::atomic<int> learnTarget { -1 };
    std::array<std::atomic<int>, 128> ccMap {};

    // Spielhilfen und IDEA
    ayx::music::NoteProcessor noteProc;
    ayx::music::IdeaPlayer ideaPlayer;
    ayx::music::IdeaSlot ideaSlot;
    ayx::music::IdeaPattern idea, audioIdea;
    std::atomic<bool> ideaPlaying { false };
    std::uint32_t ideaSeed = 1;
    std::atomic<double> lastBpm { 140.0 };

    juce::MidiBuffer combined, processed, midiPart;
    std::vector<float> monoScratch = std::vector<float> (512, 0.f);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AyjaxNightProcessor)
};
