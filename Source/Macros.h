#pragma once

#include <array>
#include <atomic>
#include <juce_data_structures/juce_data_structures.h>
#include "Params.h"

// Die vier Hauptregler MOOD / SPACE / GRIT / MOTION.
// Jeder Makro schiebt viele Parameter gleichzeitig - jeder Eintrag der Tabelle sagt: welcher Parameter, wie weit (depth,
// Anteil des ganzen Regelwegs, +/-) und mit welcher Kurve (curve, > 1 = wirkt erst gegen Ende stark).
// Makro in der Mitte (50 %) = der Klang des Presets genau so, wie er gespeichert ist. Nach links/rechts geht es in
// beide Richtungen weg. Die Tabelle gehört zum Preset (eigene Tabelle pro Preset möglich), Standard kommt aus dem Code.
namespace ayx
{
    enum MacroIndex : int { MacroMood = 0, MacroSpace, MacroGrit, MacroMotion, NumMacros };

    struct MacroEntry
    {
        int macro = 0;          // MacroIndex
        int target = 0;         // params::P
        float depth = 0.f;      // -1..1 (normierter Regelweg)
        float curve = 1.f;      // Kurve
    };

    struct MacroTable
    {
        static constexpr int maxEntries = 64;
        std::array<MacroEntry, maxEntries> entries {};
        int count = 0;

        // ersetzt einen vorhandenen Eintrag (gleicher Makro + Ziel) oder hängt an; depth == 0 entfernt ihn
        void set (int macro, int target, float depth, float curve = 1.f);
        const MacroEntry* find (int macro, int target) const;

        // Makrowert 0..1 -> Versatz -1..1 mit Kurve, symmetrisch um die Mitte
        static float shape (float m, float curve) noexcept;

        // norm: normierte Parameterwerte (Count Stück), werden in place verschoben und auf 0..1 begrenzt
        void apply (const float* macroValues, float* norm) const noexcept;

        juce::ValueTree toTree() const;
        static MacroTable fromTree (const juce::ValueTree&);
        static MacroTable defaults();

        static const char* macroId (int m);           // "mood", "space", ...
        static int macroFromId (const juce::String&);

        bool operator== (const MacroTable& o) const noexcept;
    };

    // Übergabe der Tabelle vom Message-Thread an den Audio-Thread ohne Sperren (Seqlock auf atomaren Feldern).
    class MacroSlot
    {
    public:
        MacroSlot() { publish (MacroTable::defaults()); }
        void publish (const MacroTable&) noexcept;              // Message-Thread
        bool tryRead (MacroTable& out) const noexcept;          // Audio-Thread: false = wird gerade geschrieben, alte Kopie behalten
        MacroTable read() const noexcept;                       // Message-Thread

    private:
        std::atomic<unsigned> seq { 0 };
        std::atomic<int> count { 0 };
        std::array<std::atomic<int>, MacroTable::maxEntries> macro {}, target {};
        std::array<std::atomic<float>, MacroTable::maxEntries> depth {}, curve {};
    };
}
