#pragma once

#include <string>
#include <string_view>
#include <vector>
#include "IdeaTypes.h"

// IDEA – Stil-Profile. Kommen als Daten aus idea_profiles.json (eingebettet; zum Tunen die Datei ändern).
// Alle Gewichte sind ganze Zahlen, damit jede Idee auf jedem System gleich herauskommt.
namespace ayx::idea
{
    struct Progression
    {
        std::vector<int> degrees;            // Stufen 0..6 (i = 0, III = 2, iv = 3, v = 4, VI = 5, VII = 6)
        std::vector<int> halfBars;           // Dauer je Akkord in halben Takten (leer = je 2 = ein Takt)
        int weight = 1;
        std::array<int, 3> moodWeight { 100, 100, 100 };   // Dark, Sad, Hype in %
    };

    struct Pattern
    {
        std::string name;
        std::string steps;                   // 16 Zeichen je Takt: x Anschlag, - halten, . Pause, 0-4 Akkordton (Arpeggio), r zufälliger Akkordton
        int weight = 1;
    };

    struct MelodyRules
    {
        std::array<int, 2> motifBars { 50, 50 };   // Gewichte für 1 / 2 Takte Motivlänge
        int notesMin = 3, notesMax = 6;             // Töne je Motiv-Takt (bei Dichte 0 / 100)
        int restMin = 25, restMax = 55;             // angestrebter Pausenanteil in % (bei Dichte 100 / 0)
        int maxLeap = 7;                            // größter erlaubter Sprung (Halbtöne)
        int leapChance = 12;                        // % Sprung statt Schritt
        int syncopation = 20;                       // % Gewicht für Offbeat-Einsätze
        int triplets = 0;                           // % Chance auf eine Triolen-Verzierung je Phrase
        int longNotes = 40;                         // % Töne, die bis zum nächsten klingen
        int descend = 50;                           // % Neigung abwärts (EMO: fallende Linien)
        int lowestNote = 60, highestNote = 84;      // Register C4..C6
    };

    struct ScoreWeights
    {
        int chordToneStrong = 30, leaps = 15, repetition = 15, range = 10, rests = 15, variety = 10, ending = 20, sameNote = 15, stepwise = 10, contour = 10;
    };

    struct StyleProfile
    {
        std::string name;
        int bpm = 120;
        std::vector<Progression> progressions, progressionsMajor;
        std::array<int, 3> harmonicRhythm { 60, 30, 10 };            // Gewichte: wie notiert / doppelt so lang / halb so lang
        std::array<int, static_cast<size_t> (ChordKind::count)> chordKinds {};   // Gewichte je Akkordtyp
        std::vector<Pattern> chordPatterns, bassPatterns;
        MelodyRules melody;
        int bassSlide = 20;                                           // % Slide in den nächsten Grundton
        int chordLow = 48, chordHigh = 72, bassLow = 24, bassHigh = 36;
    };

    struct MoodRules
    {
        std::array<int, static_cast<size_t> (ChordKind::count)> chordKinds {};   // Faktor in % je Akkordtyp
        int densityShift = 0;            // auf den Dichte-Regler
        int registerShift = 0;           // Halbtöne für Melodie und Akkorde
        int majorDominant = 0;           // % Chance: Stufe v als Dur (Leitton) - "Skalenwahl" Richtung harmonisch Moll
    };

    struct Profiles
    {
        int version = 0;
        int candidates = 30;
        ScoreWeights score;
        std::array<MoodRules, 3> moods {};
        std::vector<StyleProfile> styles;

        // false + Fehlermeldung, wenn die Datei kaputt ist
        bool load (std::string_view json, std::string* error = nullptr);
        int styleIndex (const std::string& name) const noexcept;
    };
}
