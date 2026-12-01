#pragma once

#include <array>
#include <vector>

// Tonarten und Skalen (Scale Lock, Akkorde, IDEA). Reine Daten und Funktionen, echtzeitfest.
namespace ayx::music
{
    struct ScaleDef { int size; std::array<int, 7> steps; };

    // Reihenfolge = params::scaleNames()
    inline const ScaleDef& scaleDef (int type) noexcept
    {
        static const ScaleDef defs[] = {
            { 7, { 0, 2, 3, 5, 7, 8, 10 } },    // MINOR (natürlich Moll)
            { 7, { 0, 2, 3, 5, 7, 8, 11 } },    // HARMONIC MINOR
            { 7, { 0, 2, 3, 5, 7, 9, 11 } },    // MELODIC MINOR
            { 7, { 0, 1, 3, 5, 7, 8, 10 } },    // PHRYGIAN
            { 7, { 0, 2, 3, 5, 7, 9, 10 } },    // DORIAN
            { 7, { 0, 2, 4, 5, 7, 9, 11 } },    // MAJOR
            { 5, { 0, 3, 5, 7, 10, 0, 0 } },    // MINOR PENTA
            { 5, { 0, 2, 4, 7, 9, 0, 0 } },     // MAJOR PENTA
            { 7, { 0, 1, 4, 5, 7, 8, 10 } },    // HIJAZ (phrygisch-dominant)
            { 6, { 0, 3, 5, 6, 7, 10, 0 } } };  // BLUES
        return defs[type < 0 ? 0 : (type > 9 ? 9 : type)];
    }

    inline int mod12 (int n) noexcept { return ((n % 12) + 12) % 12; }

    inline bool inScale (int note, int root, int type) noexcept
    {
        const auto& s = scaleDef (type);
        const int pc = mod12 (note - root);
        for (int i = 0; i < s.size; ++i) if (s.steps[static_cast<size_t> (i)] == pc) return true;
        return false;
    }

    // nächste Note in der Skala (bei Gleichstand nach unten)
    inline int snap (int note, int root, int type) noexcept
    {
        if (inScale (note, root, type)) return note;
        for (int d = 1; d <= 6; ++d)
        {
            if (note - d >= 0 && inScale (note - d, root, type)) return note - d;            // im MIDI-Bereich bleiben
            if (note + d <= 127 && inScale (note + d, root, type)) return note + d;
        }
        return note;
    }

    // Stufe (0 = Grundton der Oktave 0) <-> Note. Stufen dürfen negativ sein.
    inline int degreeToNote (int degree, int root, int type, int baseNote) noexcept
    {
        const auto& s = scaleDef (type);
        const int oct = degree >= 0 ? degree / s.size : -((-degree + s.size - 1) / s.size);
        const int idx = degree - oct * s.size;
        return baseNote + root + 12 * oct + s.steps[static_cast<size_t> (idx)];
    }

    // Stufe einer Note in der Skala (Note muss in der Skala liegen; sonst die nächste darunter)
    inline int noteToDegree (int note, int root, int type, int baseNote) noexcept
    {
        const auto& s = scaleDef (type);
        const int rel = note - baseNote - root;
        const int oct = rel >= 0 ? rel / 12 : -((-rel + 11) / 12);
        const int pc = rel - oct * 12;
        int idx = 0;
        for (int i = 0; i < s.size; ++i) if (s.steps[static_cast<size_t> (i)] <= pc) idx = i;
        return oct * s.size + idx;
    }

    // Akkord-Intervalle (Reihenfolge = params::chordNames()); die SCALE-Akkorde werden in der Skala geschichtet
    inline int chordNotes (int chordType, int note, bool scaleOn, int root, int type, int* out) noexcept
    {
        static const int iv[][5] = {
            { 0, -1, -1, -1, -1 },   // OFF
            { 0, 3, 7, -1, -1 },     // MINOR
            { 0, 3, 7, 10, -1 },     // MINOR 7
            { 0, 3, 7, 10, 14 },     // MINOR 9
            { 0, 3, 7, 14, -1 },     // ADD9 (Moll mit None)
            { 0, 2, 7, -1, -1 },     // SUS2
            { 0, 5, 7, -1, -1 },     // SUS4
            { 0, 7, 12, -1, -1 },    // POWER
            { 0, 12, -1, -1, -1 },   // OCTAVE
            { 0, 4, 7, -1, -1 },     // MAJOR
            { 0, 4, 7, 11, -1 } };   // MAJOR 7
        int count = 0;
        if (chordType >= 11)
        {
            // in der Skala geschichtete Terzen (Stufe, +2, +4, (+6))
            const int deg = noteToDegree (snap (note, root, type), root, type, 0);
            const int n = chordType == 11 ? 3 : 4;
            for (int k = 0; k < n; ++k) out[count++] = degreeToNote (deg + 2 * k, root, type, 0);
            return count;
        }
        const int t = chordType < 0 ? 0 : (chordType > 10 ? 10 : chordType);
        for (int k = 0; k < 5 && iv[t][k] >= 0; ++k)
        {
            int n = note + iv[t][k];
            if (scaleOn && k > 0) n = snap (n, root, type);
            bool dup = false;
            for (int j = 0; j < count; ++j) dup = dup || out[j] == n;
            if (! dup) out[count++] = n;
        }
        return count;
    }
}
