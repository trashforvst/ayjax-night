// Lädt das fertig gebaute VST3 wie eine DAW (JUCE-Host) und prüft es von außen:
// Instrument-Kennung, MIDI-Eingang, Parameter, Klang mit MIDI, Zustand speichern/laden, Oberfläche öffnen.
//
//   NightHostCheck "build/AyjaxNight_artefacts/Release/VST3/AYJAX NIGHT.vst3"
//
// Rückgabewert 0 = alles grün.

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include <cstdio>

namespace
{
    int checks = 0, failures = 0;
    void check (bool ok, const juce::String& what)
    {
        ++checks;
        if (! ok) ++failures;
        std::printf ("    %s  %s\n", ok ? "ok  " : "FAIL", what.toRawUTF8());
    }

    float renderNote (juce::AudioPluginInstance& p, double sr, int block, int note)
    {
        juce::AudioBuffer<float> b (2, block);
        juce::MidiBuffer midi;
        float peak = 0.f;
        for (int i = 0; i < static_cast<int> (1.5 * sr / block); ++i)
        {
            midi.clear();
            if (i == 0) midi.addEvent (juce::MidiMessage::noteOn (1, note, 0.8f), 0);
            if (i == static_cast<int> (0.6 * sr / block)) midi.addEvent (juce::MidiMessage::noteOff (1, note), 0);
            b.clear();
            p.processBlock (b, midi);
            peak = std::max (peak, b.getMagnitude (0, block));
        }
        return peak;
    }
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    if (argc < 2) { std::printf ("usage: NightHostCheck <plugin.vst3>\n"); return 2; }
    const juce::String path (argv[1]);

    juce::VST3PluginFormat fmt;
    juce::OwnedArray<juce::PluginDescription> found;
    fmt.findAllTypesForFile (found, path);
    std::printf ("\n== VST3 von aussen (JUCE-Host): %s\n", path.toRawUTF8());
    check (found.size() == 1, "genau ein Plugin in der Datei (" + juce::String (found.size()) + ")");
    if (found.isEmpty()) return 1;
    const auto& d = *found[0];
    check (d.name == "AYJAX NIGHT", "Name: " + d.name);
    check (d.isInstrument, "als Instrument gemeldet (FL Studio: Generator)");
    check (d.category.containsIgnoreCase ("Instrument") && d.category.containsIgnoreCase ("Synth"), "Kategorie: " + d.category);
    check (d.manufacturerName.isNotEmpty() && ! d.manufacturerName.containsIgnoreCase ("juce"), "Hersteller: " + d.manufacturerName);

    for (int sri : { 44100, 48000, 96000 })
        for (int block : { 64, 512 })
        {
            const double sr = sri;
            juce::String err;
            auto inst = fmt.createInstanceFromDescription (d, sr, block, err);
            check (inst != nullptr, "Instanz bei " + juce::String (sri) + " Hz / " + juce::String (block) + " " + err);
            if (inst == nullptr) continue;
            inst->setPlayConfigDetails (0, 2, sr, block);
            inst->prepareToPlay (sr, block);
            check (inst->acceptsMidi() && ! inst->producesMidi(), "MIDI rein, kein MIDI raus");
            check (inst->getTotalNumInputChannels() == 0 && inst->getTotalNumOutputChannels() == 2, "keine Audio-Eingaenge, Stereo-Ausgang ("
                   + juce::String (inst->getTotalNumInputChannels()) + "/" + juce::String (inst->getTotalNumOutputChannels()) + ")");
            const float pk = renderNote (*inst, sr, block, 60);
            check (pk > 0.01f && pk < 1.f, "Ton auf MIDI-Note (Spitze " + juce::String (juce::Decibels::gainToDecibels (pk), 1) + " dBFS)");

            if (sri == 48000 && block == 512)
            {
                const auto& params = inst->getParameters();
                int visible = 0;
                for (auto* prm : params) visible += prm->isAutomatable() ? 1 : 0;
                check (visible >= 120, "automatisierbare Parameter: " + juce::String (visible) + " (dazu die versteckten MIDI-CC-Parameter des VST3-Wrappers)");
                bool namesOk = true;
                for (auto* prm : params) namesOk = namesOk && prm->getName (64).isNotEmpty();
                check (namesOk, "alle Parameter haben Namen");

                // Zustand: Parameter verstellen, speichern, in neue Instanz laden
                params[0]->setValueNotifyingHost (0.123f);
                params[3]->setValueNotifyingHost (0.877f);
                juce::MemoryBlock state;
                inst->getStateInformation (state);
                auto other = fmt.createInstanceFromDescription (d, sr, block, err);
                other->setPlayConfigDetails (0, 2, sr, block);
                other->prepareToPlay (sr, block);
                other->setStateInformation (state.getData(), static_cast<int> (state.getSize()));
                const auto& p2 = other->getParameters();
                check (std::abs (p2[0]->getValue() - 0.123f) < 0.002f && std::abs (p2[3]->getValue() - 0.877f) < 0.002f, "Zustand ueber den Host gespeichert und geladen ("
                       + juce::String (state.getSize()) + " Bytes)");

                // Oberfläche öffnen und schließen
                std::unique_ptr<juce::AudioProcessorEditor> ed (inst->createEditorAndMakeActive());
                check (ed != nullptr && ed->getWidth() > 400 && ed->getHeight() > 300, "Oberflaeche oeffnet (" + juce::String (ed ? ed->getWidth() : 0) + "x" + juce::String (ed ? ed->getHeight() : 0) + ")");
                if (ed != nullptr) inst->editorBeingDeleted (ed.get());
                ed.reset();
                other->releaseResources();
            }
            inst->releaseResources();
        }

    std::printf ("\n%d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
