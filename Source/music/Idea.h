#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_data_structures/juce_data_structures.h>

// IDEA: Melodie-Generator (dunkel, melodisch, wenige Töne, Wiederholungen mit kleinen Abweichungen),
// Übergabe an den Audio-Thread, Vorspielen zum Song-Tempo und MIDI-Export.
namespace ayx::music
{
    struct IdeaNote
    {
        int step = 0;          // Start in Sechzehnteln
        int length = 1;        // Länge in Sechzehnteln
        int note = 60;         // MIDI-Note
        float velocity = 0.8f;
    };

    struct IdeaPattern
    {
        static constexpr int maxNotes = 96;
        int bars = 4;
        int count = 0;
        std::array<IdeaNote, maxNotes> notes {};
        int totalSteps() const noexcept { return bars * 16; }
        bool operator== (const IdeaPattern&) const noexcept;
    };

    struct IdeaSettings
    {
        int root = 0, scaleType = 0;
        int bars = 4;          // 2 oder 4
        int density = 1;       // 0 wenig, 1 mittel, 2 viel
        int style = 0;         // 0 Trap, 1 Cloud, 2 Drill
        std::uint32_t seed = 1;
    };

    // neue Melodie
    IdeaPattern generateIdea (const IdeaSettings&);
    // Rhythmus behalten, Töne neu
    IdeaPattern rerollNotes (const IdeaPattern& keepRhythm, const IdeaSettings&);
    // Töne (Reihenfolge) behalten, Rhythmus neu
    IdeaPattern rerollRhythm (const IdeaPattern& keepNotes, const IdeaSettings&);

    // MIDI-Datei (960 Ticks pro Viertel, Tempo-Angabe) und zurück
    juce::MidiFile toMidiFile (const IdeaPattern&, double bpm);
    IdeaPattern fromMidiFile (const juce::MidiFile&, int bars);

    juce::ValueTree toTree (const IdeaPattern&);
    IdeaPattern fromTree (const juce::ValueTree&);

    // Übergabe Message-Thread -> Audio-Thread ohne Sperren (Seqlock auf atomaren Feldern)
    class IdeaSlot
    {
    public:
        void publish (const IdeaPattern&) noexcept;
        bool tryRead (IdeaPattern& out) const noexcept;

    private:
        std::atomic<unsigned> seq { 0 };
        std::atomic<int> bars { 4 }, count { 0 };
        std::array<std::atomic<int>, IdeaPattern::maxNotes> step {}, length {}, note {};
        std::array<std::atomic<float>, IdeaPattern::maxNotes> vel {};
    };

    // Spielt das Muster als MIDI im Audio-Thread ab (Schleife). Mit laufendem Host: an der Song-Position ausgerichtet.
    class IdeaPlayer
    {
    public:
        void prepare (double sampleRate) { sr = sampleRate; reset(); }
        void reset() noexcept { pos = 0.0; activeCount = 0; wasPlaying = false; }

        // fügt Note-Ons/-Offs in midi ein. play = Vorspielen an
        void process (juce::MidiBuffer& midi, int numSamples, bool play, double bpm, bool hostPlaying, bool hasPpq, double ppq, const IdeaPattern&) noexcept;

        std::atomic<float> position { -1.f };       // Sechzehntel im Muster (für die Anzeige), -1 = steht

    private:
        void stopAll (juce::MidiBuffer& midi, int at) noexcept;
        double sr = 48000.0, pos = 0.0;
        bool wasPlaying = false;
        std::array<int, 32> active {};
        int activeCount = 0;
    };
}
