#pragma once

#include <array>
#include <cstdint>
#include <initializer_list>
#include <string>
#include <vector>

// IDEA – Grundtypen des Melodie- und Akkord-Generators. Reines C++20, ohne JUCE.
namespace ayx::idea
{
    // Zeitraster: 96 Ticks pro Viertel (1/16 = 24, 1/8 = 48, 1/16-Triole = 16, 1/8-Triole = 32), 4/4-Takt
    constexpr int ticksPerQuarter = 96;
    constexpr int ticksPerStep = 24;                 // 1/16
    constexpr int stepsPerBar = 16;
    constexpr int ticksPerBar = ticksPerQuarter * 4;

    // Skalen der IDEA (Reihenfolge = Auswahl in der Oberfläche)
    enum class Scale { NaturalMinor = 0, HarmonicMinor, Phrygian, Dorian, MinorPenta, Major, count };
    enum class Mood { Dark = 0, Sad, Hype, count };

    const char* scaleName (Scale) noexcept;
    const char* moodName (Mood) noexcept;

    // Zufall: eigener Generator (SplitMix64), damit gleiche Seeds auf jedem System gleiche Ideen ergeben.
    // Nur ganze Zahlen - keine Gleitkomma-Verteilungen.
    class Rng
    {
    public:
        explicit Rng (std::uint64_t seed) noexcept : s (seed * 0x9E3779B97F4A7C15ull + 0x632BE59BD9B4E019ull) {}
        std::uint64_t next() noexcept
        {
            std::uint64_t z = (s += 0x9E3779B97F4A7C15ull);
            z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
            z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
            return z ^ (z >> 31);
        }
        // 0 .. n-1
        int below (int n) noexcept { return n <= 1 ? 0 : static_cast<int> (next() % static_cast<std::uint64_t> (n)); }
        // a .. b (einschließlich)
        int range (int a, int b) noexcept { return b <= a ? a : a + below (b - a + 1); }
        // wahr mit percent % Wahrscheinlichkeit
        bool chance (int percent) noexcept { return below (100) < percent; }
        // Index nach Gewichten (ganze Zahlen >= 0); -1 wenn alle 0. Geht mit jeder Liste von ints.
        template <typename List>
        int weighted (const List& w) noexcept
        {
            long long total = 0;
            int n = 0;
            for (int x : w) { total += x > 0 ? x : 0; ++n; }
            if (total <= 0) return -1;
            long long r = static_cast<long long> (next() % static_cast<std::uint64_t> (total));
            int k = 0;
            for (int x : w)
            {
                const int v = x > 0 ? x : 0;
                if (r < v) return k;
                r -= v;
                ++k;
            }
            return n - 1;
        }
        int weighted (std::initializer_list<int> w) noexcept { return weighted<std::initializer_list<int>> (w); }

    private:
        std::uint64_t s;
    };

    // Teil-Seed aus Haupt-Seed, Zweck und Zähler (z. B. Kandidat Nummer k)
    inline std::uint64_t mixSeed (std::uint64_t a, std::uint64_t b, std::uint64_t c = 0) noexcept
    {
        std::uint64_t h = a * 0xD6E8FEB86659FD93ull ^ (b + 0x9E3779B97F4A7C15ull + (a << 6) + (a >> 2));
        h ^= c * 0xA0761D6478BD642Full + (h << 7) + (h >> 3);
        Rng r (h);
        return r.next();
    }

    struct Note
    {
        int start = 0;            // Ticks ab Anfang der Idee
        int length = 0;           // Ticks
        int pitch = 60;           // MIDI-Note
        int velocity = 90;        // 1..127
        bool slide = false;       // Bass: gleitet in die nächste Note (für 808)
        bool operator== (const Note&) const = default;
    };

    enum class ChordKind { Triad = 0, Seventh, Add9, Sus2, NoFifth, Open, Dark, count };
    const char* chordKindName (ChordKind) noexcept;

    struct Chord
    {
        int start = 0, length = 0;          // Ticks
        int degree = 0;                     // Stufe 0..6 in der Harmonie-Skala
        ChordKind kind = ChordKind::Triad;
        int rootPc = 0;                     // Tonklasse des Grundtons 0..11 (absolut, C = 0)
        std::vector<int> tones;             // Tonklassen aller Akkordtöne (absolut)
        std::vector<int> voicing;           // gesetzte MIDI-Noten, aufsteigend
        bool operator== (const Chord&) const = default;
    };

    struct Settings
    {
        int root = 0;                       // 0 = C .. 11 = B
        Scale scale = Scale::NaturalMinor;
        int style = 0;                      // Index in Profiles::styles
        int bars = 4;                       // 2, 4 oder 8
        int density = 50;                   // 0 = viel Luft .. 100 = mehr Töne
        Mood mood = Mood::Dark;
        bool operator== (const Settings&) const = default;
    };

    // Die Seeds einer Idee: ein Seed je Bereich. Sind alle gleich, ist der sichtbare Seed eine einzige Zahl
    // ("4821"), sonst "Akkorde.Melodie.Rhythmus.Bass" ("4821.1033.4821.4821").
    struct Key
    {
        std::uint32_t chords = 1, melody = 1, rhythm = 1, bass = 1;
        static Key single (std::uint32_t s) noexcept { return { s, s, s, s }; }
        bool operator== (const Key&) const = default;
        std::string toString() const;
        static bool fromString (const std::string&, Key& out);
    };
    constexpr std::uint32_t maxSeed = 99999;

    // Bewertung der gewählten Melodie (0..100 je Kriterium, total gewichtet)
    struct Score
    {
        int total = 0;
        int chordToneStrong = 0, leaps = 0, repetition = 0, range = 0, rests = 0, variety = 0, ending = 0, sameNote = 0, stepwise = 0, contour = 0;
    };

    // Abschnitt der Melodie: A = Motiv, V = Abwandlung, B = Antwort, C = Schlusswendung
    struct Phrase
    {
        int start = 0, length = 0;
        char role = 'A';
        bool operator== (const Phrase&) const = default;
    };

    struct Idea
    {
        Settings settings;
        Key key;
        Scale effectiveScale = Scale::NaturalMinor;   // nach Mood (z. B. Hype: harmonisch Moll für die Dominante)
        int bars = 4;
        int bpm = 120;                                // typisches Tempo des Stils
        std::vector<Chord> chords;
        std::vector<Note> chordNotes, melody, bass;
        std::vector<Phrase> phrases;
        int restTargetPct = 40;                       // angestrebter Pausenanteil der Melodie (aus Dichte und Stil)
        Score score;
        int candidates = 0;                           // wie viele Melodien verglichen wurden
        int totalTicks() const noexcept { return bars * ticksPerBar; }
        bool operator== (const Idea& o) const
        {
            return settings == o.settings && key == o.key && bars == o.bars && chords == o.chords
                && chordNotes == o.chordNotes && melody == o.melody && bass == o.bass;
        }
    };

    // Prüfsumme einer Idee (für Determinismus-Tests: gleiche Zahl auf Windows und Linux)
    std::uint64_t fingerprint (const Idea&) noexcept;
}
