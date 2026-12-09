#pragma once

#include "IdeaTypes.h"
#include "Profiles.h"

// IDEA – erzeugt eine Idee (Akkorde, Begleitung, Melodie, Bass) nach Regeln und Qualitätsfilter. Ohne JUCE.
//
// Seeds je Bereich (Key): chords -> Akkordfolge, Akkordtypen, Voicings; rhythm -> Begleitmuster und Melodie-Rhythmus;
// melody -> Tonhöhen der Melodie (bis zu 30 Kandidaten auf dem festen Rhythmus, der beste gewinnt); bass -> Bassmuster und Slides.
// So bleibt z. B. bei "Nur Melodie neu" (neuer melody-Seed) alles andere gleich.
namespace ayx::idea
{
    Idea generate (const Settings&, const Key&, const Profiles&);

    // Kennzahlen einer Melodie (für Bewertung, Tests und Bericht)
    struct MelodyStats
    {
        int notes = 0;
        int inScalePct = 100;          // Töne in der Skala (oder Akkordton eines Akkords mit Leitton)
        int chordToneStrongPct = 0;    // Töne auf Zählzeiten, die Akkordtöne sind
        int strongNotes = 0;
        int maxLeap = 0;               // größter Sprung (Halbtöne)
        int leapsOverLimit = 0;        // Sprünge über der Stilgrenze
        int unrecoveredLeaps = 0;      // Sprung (>= 5) und danach weiter in dieselbe Richtung
        int range = 0;                 // Tonumfang (Halbtöne)
        int restPct = 0;               // Pausenanteil (Zeit ohne klingende Melodienote)
        int restTargetPct = 0;
        int motifReturnPct = 0;        // Ähnlichkeit der Motiv-Wiederkehr (Rhythmus und Intervalle)
        int maxSameRun = 0;            // längste Folge gleicher Töne
        int sameTransitionsPct = 0;    // Anteil Tonwiederholungen an allen Übergängen
        int stepwisePct = 0;           // Anteil Sekunden und Terzen (<= 4 Halbtöne)
        int distinctLengths = 0;
        int offbeatPct = 0;            // Einsätze nicht auf einer Zählzeit
        bool stableEnd = false;        // Schluss auf Grundton, Terz oder Quinte der Tonart
        bool leadingToneEnd = false;
        int zigzagRuns = 0, monotoneRuns = 0;
        int triplets = 0;
    };

    MelodyStats melodyStats (const Idea&, const Profiles&);
    Score scoreMelody (const MelodyStats&, const Profiles&);

    // Kennzahlen der Akkorde
    struct ChordStats
    {
        int changes = 0;
        int avgMovePerVoiceX10 = 0;    // mittlere Bewegung je Stimme bei Akkordwechseln (Zehntel Halbtöne)
        int maxMove = 0;               // größte Gesamtbewegung bei einem Wechsel
        bool inRegister = true;
        bool tonesCorrect = true;      // Voicing enthält genau die Akkordtöne
    };
    ChordStats chordStats (const Idea&, const Profiles&);

    // die Zählzeit-Stelle in Ticks: Einsätze auf einem Viertel
    inline bool onBeat (int tick) noexcept { return tick % ticksPerQuarter == 0; }

    // Akkord, der zur Zeit t klingt
    const Chord* chordAt (const Idea&, int tick) noexcept;
}
