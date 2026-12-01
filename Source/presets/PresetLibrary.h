#pragma once

#include <juce_core/juce_core.h>
#include "Macros.h"

// Presets: Werkspresets (JSON in Source/presets/factory/, als BinaryData eingebaut) und eigene Presets
// (gleiches JSON-Format) im Benutzerordner: <Dokumente>/AYJAX/Night/Presets/<Kategorie>/<Name>.json
// Favoriten stehen in <Dokumente>/AYJAX/Night/favorites.txt. Alles hier läuft nur im Message-Thread.
//
// Format (fehlende Parameter = Standardwert, Werte in echten Einheiten wie am Regler):
// {
//   "name": "Glass Hours", "category": "Bells",
//   "params": { "a_engine": "BELL", "a_bellBright": 55, "rev_mix": 32, ... },
//   "macros": { "mood": { "a_bellInharm": [0.15, 1.0] }, ... },     // optional: Abweichungen von der Standard-Tabelle
//   "macroTable": [ ["mood", "a_cutoff", 0.3, 1.1], ... ]            // optional: komplette Tabelle (eigene Presets)
// }
namespace ayx
{
    struct Preset
    {
        juce::String name, category, file;
        std::array<float, params::Count> values {};     // alle Parameter, echte Einheiten
        MacroTable macros;
    };

    // Eintrag in der Preset-Liste (Werk oder eigen)
    struct PresetRef
    {
        juce::String name, category;
        bool factory = true;
        int index = -1;                 // Werkspreset: Index in factory()
        juce::File file;                // eigenes Preset
        juce::String key() const { return factory ? "factory:" + name : "user:" + file.getFullPathName(); }
    };

    class PresetLibrary
    {
    public:
        static const juce::Array<Preset>& factory();             // nach Kategorie, dann Dateiname sortiert
        static const juce::StringArray& categories();            // feste Reihenfolge
        static bool parse (const juce::String& json, Preset& out, juce::String& error);
        static juce::String toJson (const Preset&);
        static int indexOf (const juce::String& name);           // Werkspreset, -1 = nicht gefunden

        // eigene Presets
        static juce::File userRoot();
        static void setUserRootForTests (const juce::File&);
        static juce::Array<PresetRef> all();                     // Werk + eigene, nach Kategorie sortiert
        static bool load (const PresetRef&, Preset& out);
        static juce::String save (const Preset&, bool overwrite, juce::File* written = nullptr);   // Fehlertext, leer = ok
        static juce::String rename (const PresetRef&, const juce::String& newName);
        static juce::String remove (const PresetRef&);
        static juce::String sanitise (const juce::String& name);

        // Favoriten
        static bool isFavorite (const juce::String& key);
        static void setFavorite (const juce::String& key, bool);
    };
}
