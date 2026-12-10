#pragma once

#include <array>
#include <vector>
#include <juce_data_structures/juce_data_structures.h>
#include "../music/idea/Generator.h"
#include "../music/idea/DefaultProfiles.h"

// IDEA – alles, was zur Idee eines Projekts gehört (Message-Thread):
// Einstellungen, Seeds, Sperren je Bereich, Verlauf der letzten 30 Ideen mit Favoriten, Optionen je Spur
// (Oktave, Transponieren, stumm, Klang der Vorschau), Humanize und Loop. Wird versioniert im Projekt gespeichert.
// Erzeugt wird hier im Message-Thread (eine Idee braucht etwa 0,1 ms); der Audio-Thread bekommt nur fertige Töne.
namespace ayx::idea
{
    enum class Part { Chords = 0, Melody, Rhythm, Bass, count };
    enum TrackId { TrackChords = 0, TrackMelody = 1, TrackBass = 2, TrackCount = 3 };

    const char* partName (Part) noexcept;
    const char* trackName (int track) noexcept;          // "Chords", "Melody", "Bass"
    juce::String rootName (int root);                    // "C", "C#", ... "B"
    juce::String styleName (int style);                  // "CLOUD", "TRAP", ...

    struct TrackOptions
    {
        int octave = 0;                                  // -2 .. +2
        int transpose = 0;                               // -12 .. +12 Halbtöne
        bool mute = false;
        juce::String sound;                              // Name eines Werkspresets; leer = der eingestellte Klang
        bool operator== (const TrackOptions&) const = default;
    };

    struct HistoryEntry
    {
        Settings settings;
        Key key;
        bool favorite = false;
    };

    class IdeaSession
    {
    public:
        static constexpr int maxHistory = 30;
        static constexpr int treeVersion = 1;
        static const juce::Identifier treeType;          // "IDEAGEN"

        IdeaSession();

        // Zufall für neue Seeds; Tests setzen ihn fest
        void setRandomSeed (juce::int64 s) { random.setSeed (s); }

        const Idea& idea() const noexcept { return current; }
        const Settings& settings() const noexcept { return history[static_cast<size_t> (pos)].settings; }
        const Key& key() const noexcept { return history[static_cast<size_t> (pos)].key; }
        juce::String keyText() const { return juce::String (key().toString()); }

        // Bedienung
        void newIdea();                                  // neue Seeds für alle nicht gesperrten Bereiche
        void renew (Part);                               // nur diesen Bereich neu (auch wenn er gesperrt ist)
        void setSettings (const Settings&);              // gleiche Seeds, neue Einstellungen
        bool setKeyText (const juce::String&);           // Seed eintippen ("4821" oder "4821.1033.4821.17")
        void loadEntry (const Settings&, const Key&);    // z. B. aus Tests: genau diese Idee

        bool canBack() const noexcept { return pos > 0; }
        bool canForward() const noexcept { return pos + 1 < static_cast<int> (history.size()); }
        void back();
        void forward();
        void jumpTo (int index);
        int historyPos() const noexcept { return pos; }
        int historySize() const noexcept { return static_cast<int> (history.size()); }
        const HistoryEntry& entry (int i) const { return history[static_cast<size_t> (i)]; }
        bool isFavorite() const noexcept { return history[static_cast<size_t> (pos)].favorite; }
        void toggleFavorite();

        // Sperren (gelten für "Neue Idee")
        bool isLocked (Part p) const noexcept { return locks[static_cast<size_t> (p)]; }
        void setLocked (Part p, bool on) { locks[static_cast<size_t> (p)] = on; ++serial; }

        TrackOptions& track (int t) { ++serial; return tracks[static_cast<size_t> (t)]; }
        const TrackOptions& trackOptions (int t) const { return tracks[static_cast<size_t> (t)]; }
        bool humanize = false, loop = true;
        bool panelOpen = false;                          // IDEA-Bereich in der Oberfläche offen
        int level = 80;                                  // Lautstärke der Vorschau 0..100

        // Töne einer Spur, wie sie gespielt und exportiert werden: Oktave/Transponieren, Bass-Slides als kurze
        // Überlappung (Mono-Glide), optional Humanize (klein, aus dem Seed – also auch wiederholbar).
        std::vector<Note> renderTrack (int track) const;
        juce::String describe() const;                   // "A minor · TRAP · 4 bars"
        juce::String fileStem() const;                   // "Night Idea Am TRAP 4821"

        // Zähler: steigt bei jeder Änderung (Oberfläche/Prozessor schauen, ob neu veröffentlicht werden muss)
        juce::uint32 changeSerial() const noexcept { return serial; }
        void touch() noexcept { ++serial; }

        juce::ValueTree toTree() const;
        bool fromTree (const juce::ValueTree&);          // false = kein gültiger IDEA-Zustand (dann bleibt alles, wie es ist)

        static Key randomKey (juce::Random&);

    private:
        void push (const Settings&, const Key&);
        void regenerate();
        void trimHistory();

        std::vector<HistoryEntry> history;
        int pos = 0;
        Idea current;
        std::array<bool, static_cast<size_t> (Part::count)> locks {};
        std::array<TrackOptions, TrackCount> tracks {};
        juce::Random random;
        juce::uint32 serial = 1;
    };
}
