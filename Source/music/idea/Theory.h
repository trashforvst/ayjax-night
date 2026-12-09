#pragma once

#include "IdeaTypes.h"

// IDEA – Musiktheorie: Skalen, Stufenakkorde, Voicings mit Stimmführung. Ohne JUCE.
namespace ayx::idea
{
    // Intervalle (Halbtöne ab Grundton) einer Skala; Melodie-Skala und Harmonie-Skala (7 Töne)
    const std::vector<int>& scaleSteps (Scale) noexcept;
    const std::vector<int>& harmonyScaleSteps (Scale) noexcept;   // Pentatonik -> natürlich Moll

    // Skala nach Mood: Hype macht aus natürlich Moll harmonisch Moll (Dominante mit Leitton); sonst unverändert
    Scale effectiveScale (Scale, Mood) noexcept;

    bool inScale (int pitch, int root, Scale) noexcept;
    int pitchClass (int pitch) noexcept;

    // Stufe -> Tonklasse (absolut) in der Harmonie-Skala; Stufen dürfen größer 6 sein (Terzschichtung)
    int degreePc (int degree, int root, Scale) noexcept;

    // Tonklassen eines Stufenakkords (Grundton zuerst); triadQuality: 0 Moll, 1 Dur, 2 vermindert, 3 übermäßig
    std::vector<int> chordTones (int degree, ChordKind, int root, Scale) noexcept;
    int triadQuality (int degree, int root, Scale) noexcept;
    std::string chordSymbol (const Chord&) noexcept;            // z. B. "Cm7", "Abadd9", "Gsus2"

    // Voicing mit kleinster Bewegung zum vorigen (leer = erster Akkord, dann zur Mitte des Registers)
    // Register lo..hi (MIDI). Liefert aufsteigende Noten.
    std::vector<int> voiceChord (const std::vector<int>& tones, ChordKind, int rootPc, const std::vector<int>& previous, int lo, int hi) noexcept;

    // Bewegung zwischen zwei Voicings (Summe der kleinsten Abstände, Halbtöne)
    int voiceMovement (const std::vector<int>& a, const std::vector<int>& b) noexcept;
}
