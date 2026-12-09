#include "Theory.h"

#include <algorithm>
#include <array>
#include <cstdlib>

namespace ayx::idea
{
    const char* scaleName (Scale s) noexcept
    {
        switch (s)
        {
            case Scale::NaturalMinor:  return "Natural Minor";
            case Scale::HarmonicMinor: return "Harmonic Minor";
            case Scale::Phrygian:      return "Phrygian";
            case Scale::Dorian:        return "Dorian";
            case Scale::MinorPenta:    return "Minor Pentatonic";
            case Scale::Major:         return "Major";
            case Scale::count:         break;
        }
        return "?";
    }

    const char* moodName (Mood m) noexcept
    {
        switch (m)
        {
            case Mood::Dark: return "Dark";
            case Mood::Sad:  return "Sad";
            case Mood::Hype: return "Hype";
            case Mood::count: break;
        }
        return "?";
    }

    const char* chordKindName (ChordKind k) noexcept
    {
        switch (k)
        {
            case ChordKind::Triad:   return "Triad";
            case ChordKind::Seventh: return "Seventh";
            case ChordKind::Add9:    return "Add9";
            case ChordKind::Sus2:    return "Sus2";
            case ChordKind::NoFifth: return "NoFifth";
            case ChordKind::Open:    return "Open";
            case ChordKind::Dark:    return "Dark";
            case ChordKind::count:   break;
        }
        return "?";
    }

    const std::vector<int>& scaleSteps (Scale s) noexcept
    {
        static const std::vector<int> defs[] = {
            { 0, 2, 3, 5, 7, 8, 10 },     // natürlich Moll
            { 0, 2, 3, 5, 7, 8, 11 },     // harmonisch Moll
            { 0, 1, 3, 5, 7, 8, 10 },     // phrygisch
            { 0, 2, 3, 5, 7, 9, 10 },     // dorisch
            { 0, 3, 5, 7, 10 },           // Moll-Pentatonik
            { 0, 2, 4, 5, 7, 9, 11 } };   // Dur
        const int k = static_cast<int> (s);
        return defs[k < 0 || k > 5 ? 0 : k];
    }

    const std::vector<int>& harmonyScaleSteps (Scale s) noexcept
    {
        // Pentatonik hat keine Terzschichtung für alle Stufen: Akkorde aus natürlich Moll, Melodie bleibt pentatonisch
        return s == Scale::MinorPenta ? scaleSteps (Scale::NaturalMinor) : scaleSteps (s);
    }

    Scale effectiveScale (Scale s, Mood) noexcept { return s; }

    int pitchClass (int pitch) noexcept { return ((pitch % 12) + 12) % 12; }

    bool inScale (int pitch, int root, Scale s) noexcept
    {
        const int pc = pitchClass (pitch - root);
        for (int st : scaleSteps (s)) if (st == pc) return true;
        return false;
    }

    int degreePc (int degree, int root, Scale s) noexcept
    {
        const auto& st = harmonyScaleSteps (s);
        const int n = static_cast<int> (st.size());
        const int idx = ((degree % n) + n) % n;
        return pitchClass (root + st[static_cast<size_t> (idx)]);
    }

    int triadQuality (int degree, int root, Scale s) noexcept
    {
        const int r = degreePc (degree, root, s), t = degreePc (degree + 2, root, s), f = degreePc (degree + 4, root, s);
        const int third = pitchClass (t - r), fifth = pitchClass (f - r);
        if (third == 3 && fifth == 7) return 0;
        if (third == 4 && fifth == 7) return 1;
        if (third == 3 && fifth == 6) return 2;
        return 3;
    }

    std::vector<int> chordTones (int degree, ChordKind kind, int root, Scale s) noexcept
    {
        std::vector<int> offs;
        switch (kind)
        {
            case ChordKind::Triad: case ChordKind::Open: offs = { 0, 2, 4 }; break;
            case ChordKind::Seventh: offs = { 0, 2, 4, 6 }; break;
            case ChordKind::Add9:    offs = { 0, 2, 4, 8 }; break;
            case ChordKind::Sus2:    offs = { 0, 1, 4 }; break;
            case ChordKind::NoFifth: offs = { 0, 2, 6 }; break;
            case ChordKind::Dark:    offs = { 0, 2, 6, 8 }; break;      // Grundton, Terz, Septime, None
            case ChordKind::count:   offs = { 0, 2, 4 }; break;
        }
        std::vector<int> pcs;
        for (int o : offs)
        {
            const int pc = degreePc (degree + o, root, s);
            if (std::find (pcs.begin(), pcs.end(), pc) == pcs.end()) pcs.push_back (pc);
        }
        return pcs;
    }

    std::string chordSymbol (const Chord& c) noexcept
    {
        static const char* names[] = { "C", "Db", "D", "Eb", "E", "F", "Gb", "G", "Ab", "A", "Bb", "B" };
        std::string out = names[c.rootPc];
        auto has = [&] (int iv) { return std::find (c.tones.begin(), c.tones.end(), pitchClass (c.rootPc + iv)) != c.tones.end(); };
        const bool minor3 = has (3), major3 = has (4), dim5 = has (6) && ! has (7), min7 = has (10), maj7 = has (11), nine = has (2);
        if (c.kind == ChordKind::Sus2) return out + "sus2";
        if (minor3 && dim5) out += (min7 ? "m7b5" : "dim");
        else if (minor3) out += "m";
        if (min7 && ! (minor3 && dim5)) out += "7";
        else if (maj7) out += "maj7";
        if (nine && ! major3 && ! minor3) out += "sus2";
        else if (nine) out += (min7 || maj7) ? "(9)" : "add9";
        (void) major3;
        return out;
    }

    int voiceMovement (const std::vector<int>& a, const std::vector<int>& b) noexcept
    {
        if (a.empty() || b.empty()) return 0;
        if (a.size() == b.size())
        {
            int sum = 0;
            for (size_t k = 0; k < a.size(); ++k) sum += std::abs (a[k] - b[k]);
            return sum;
        }
        auto nearest = [] (int x, const std::vector<int>& set)
        {
            int best = 999;
            for (int y : set) best = std::min (best, std::abs (x - y));
            return best;
        };
        int sum = 0;
        for (int x : a) sum += nearest (x, b);
        for (int y : b) sum += nearest (y, a);
        return (sum + 1) / 2;
    }

    std::vector<int> voiceChord (const std::vector<int>& tones, ChordKind kind, int rootPc, const std::vector<int>& previous, int lo, int hi) noexcept
    {
        constexpr size_t maxTones = 6, maxOpt = 8;
        const size_t nt = std::min (tones.size(), maxTones);
        if (nt == 0) return {};
        // alle Lagen jeder Tonklasse im Register (feste Felder: keine Speicheranforderung je Kombination)
        std::array<std::array<int, maxOpt>, maxTones> opt {};
        std::array<size_t, maxTones> optN {};
        for (size_t k = 0; k < nt; ++k)
        {
            for (int p = lo; p <= hi && optN[k] < maxOpt; ++p)
                if (pitchClass (p) == tones[k]) opt[k][optN[k]++] = p;
            if (optN[k] == 0) return {};
        }

        std::array<int, maxTones> bestV {}, v {};
        bool found = false;
        long long bestCost = (1ll << 60);
        const int centre = (lo + hi) / 2 - 2;
        std::array<size_t, maxTones> idx {};
        for (;;)
        {
            for (size_t k = 0; k < nt; ++k) v[k] = opt[k][idx[k]];
            for (size_t i = 1; i < nt; ++i)                                 // Einfügesortieren (höchstens 6 Töne)
                for (size_t j = i; j > 0 && v[j - 1] > v[j]; --j) std::swap (v[j - 1], v[j]);
            const int spread = v[nt - 1] - v[0];
            bool ok = true;
            if (kind == ChordKind::Open) ok = spread >= 13 && spread <= 22 && pitchClass (v[0]) == rootPc;
            else if (kind == ChordKind::Dark) ok = spread <= 19 && pitchClass (v[0]) == rootPc;
            else ok = spread <= 14;
            if (ok)
            {
                long long cost = 0;
                for (size_t k = 1; k < nt; ++k)
                {
                    const int gap = v[k] - v[k - 1];
                    if (gap == 1) cost += 6;                               // Halbton-Reibung im Akkord vermeiden
                    if (k == 1 && v[0] < 52 && gap < 5) cost += 4;          // tiefe enge Lage matscht
                }
                if (previous.empty())
                {
                    int sum = 0;
                    for (size_t k = 0; k < nt; ++k) sum += v[k];
                    cost += 2 * std::abs (sum / static_cast<int> (nt) - centre);
                }
                else
                    cost += 2 * voiceMovement (previous, std::vector<int> (v.begin(), v.begin() + static_cast<long> (nt)));
                if (cost < bestCost) { bestCost = cost; bestV = v; found = true; }
            }
            size_t k = 0;
            while (k < nt)
            {
                if (++idx[k] < optN[k]) break;
                idx[k] = 0;
                ++k;
            }
            if (k == nt) break;
        }
        if (! found) return {};
        return std::vector<int> (bestV.begin(), bestV.begin() + static_cast<long> (nt));
    }
}
