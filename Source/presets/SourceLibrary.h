#pragma once

#include <juce_core/juce_core.h>
#include "Params.h"

// Klänge (Quellen) für Sound A und Sound B.
// Ein Klang ist ein fertig eingestellter Layer: Instrument, seine drei Regler, Oktave, Filter, Hüllkurven, Pitch-Hüllkurve
// und ein abgeglichener Pegel. Effekte gehören nicht dazu (die kommen vom Preset).
// Auf der Hauptseite wählt man pro Sound einen Klang aus dieser Liste; jeder Klang unterscheidet sich hörbar von allen anderen
// (geprüft mit NightTests --source-similarity).
//
// Daten: Source/presets/sources/*.json, als BinaryData eingebaut:
// { "name": "Drop Keys", "family": "Piano", "params": { "engine": "KEYS", "keysTone": 25, ..., "level": -4.5 } }
// (Parameter-Namen wie bei Layer A ohne "a_"; fehlende = Standard)
namespace ayx
{
    struct Source
    {
        juce::String name, family;
        std::array<float, params::LayerStride> values {};     // Layer-Werte ab AEngine, echte Einheiten
    };

    class SourceLibrary
    {
    public:
        static const juce::Array<Source>& all();             // nach Familie, dann Datei sortiert
        static const juce::StringArray& families();          // feste Reihenfolge
        static juce::String familyOf (int engine);           // Familie für ein Instrument
        static int indexOf (const juce::String& name);
        // Welcher Klang liegt gerade auf diesem Layer? (Pegel, An/Aus und Panorama zählen nicht) -1 = keiner
        static int match (const std::array<float, params::Count>& values, int layer);
        // Klang in ein vollständiges Werte-Feld schreiben (Layer an, Panorama bleibt)
        static void applyTo (const Source&, std::array<float, params::Count>& values, int layer);
        static bool parse (const juce::String& json, Source& out, juce::String& error);
    };
}
