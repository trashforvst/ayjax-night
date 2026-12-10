#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <juce_audio_basics/juce_audio_basics.h>

// IDEA – Vorspielen im Audio-Thread.
//
// Die Oberfläche (Message-Thread) baut ein PlayPattern (fertige Töne je Spur, schon transponiert) und reicht es über einen
// lock-freien Dreifach-Puffer an den Audio-Thread. Der Sequencer spielt es probengenau: im Takt des Hosts (Songposition,
// Loops, Sprünge) oder frei im eigenen Tempo, mit Loop an/aus. Er gibt nur Note-On/Off in drei eigene MIDI-Puffer aus
// (Akkorde, Melodie, Bass) – die Vorschau spielt auf eigenen Stimmen und berührt die MIDI-Noten des Hosts nicht.
// Hängende Töne gibt es nicht: jeder gestartete Ton steht in einer Liste und wird bei Stopp, Sprung, neuem Muster
// oder Loop-Ende sicher beendet. Keine Speicheranforderung, keine Sperren im Audio-Thread.
namespace ayx::idea
{
    constexpr int numTracks = 3;                     // 0 Akkorde, 1 Melodie, 2 Bass
    constexpr int maxPlayNotes = 2048;

    struct PlayNote
    {
        int start = 0, end = 0;                      // Ticks (96 je Viertel) ab Anfang der Idee; end > start
        std::uint8_t track = 0, pitch = 60, velocity = 90;
    };

    struct PlayPattern
    {
        int length = 0;                              // Ticks (Loop-Länge)
        int count = 0;
        std::array<PlayNote, maxPlayNotes> notes {}; // nach Start sortiert
    };

    // Lock-freier Dreifach-Puffer: ein Schreiber, ein Leser. Der Schreiber füllt back() und ruft publish();
    // der Leser holt mit fetch() den neuesten Stand nach front(). Keiner wartet je auf den anderen.
    template <typename T>
    class TripleBuffer
    {
    public:
        T& back() noexcept { return slots[static_cast<size_t> (backIdx)]; }
        void publish() noexcept { backIdx = middle.exchange (backIdx | dirty, std::memory_order_acq_rel) & mask; }
        bool fetch() noexcept
        {
            if ((middle.load (std::memory_order_acquire) & dirty) == 0) return false;
            frontIdx = middle.exchange (frontIdx, std::memory_order_acq_rel) & mask;
            return true;
        }
        const T& front() const noexcept { return slots[static_cast<size_t> (frontIdx)]; }

    private:
        static constexpr int dirty = 4, mask = 3;
        std::array<T, 3> slots {};
        int backIdx = 0, frontIdx = 1;
        std::atomic<int> middle { 2 };
    };

    struct Transport
    {
        double sampleRate = 48000.0;
        double bpm = 140.0;
        bool hostPlaying = false;                    // Host spielt und liefert eine Songposition
        double ppq = 0.0;                            // Songposition am Blockanfang (Viertel)
    };

    class IdeaSequencer
    {
    public:
        static constexpr int ticksPerQuarter = 96;

        // Message-Thread (immer nur ein Schreiber gleichzeitig)
        PlayPattern& editPattern() noexcept { return patterns.back(); }
        void publishPattern() noexcept { patterns.publish(); }
        void setPlaying (bool on) noexcept { wantPlay.store (on); }
        void setLoop (bool on) noexcept { loop.store (on); }

        // Abfragen für die Oberfläche
        bool isPlayRequested() const noexcept { return wantPlay.load(); }
        bool isRunning() const noexcept { return running.load(); }
        bool isFollowingHost() const noexcept { return followingHost.load(); }
        double playTick() const noexcept { return uiTick.load(); }

        // Audio-Thread
        void prepare() noexcept;
        void process (const Transport&, int numSamples, std::array<juce::MidiBuffer*, numTracks>& out) noexcept;
        int soundingCount() const noexcept;          // für Tests: wie viele Töne gerade klingen

    private:
        struct Sounding { int pitch = 0; double end = 0.0; };
        struct TrackState { std::array<Sounding, 128> notes {}; int count = 0; };

        void allOff (std::array<juce::MidiBuffer*, numTracks>&, int sample) noexcept;
        void noteOn (std::array<juce::MidiBuffer*, numTracks>&, int track, int pitch, int velocity, double end, int sample) noexcept;
        void offsUpTo (std::array<juce::MidiBuffer*, numTracks>&, double tick, double a, double tps, int n, bool inclusive) noexcept;
        void chase (const PlayPattern&, double pos, double lo, std::array<juce::MidiBuffer*, numTracks>&) noexcept;
        void stop (std::array<juce::MidiBuffer*, numTracks>&, int sample) noexcept;

        TripleBuffer<PlayPattern> patterns;
        std::atomic<bool> wantPlay { false }, loop { true }, running { false }, followingHost { false };
        std::atomic<double> uiTick { 0.0 };

        // nur Audio-Thread
        std::array<TrackState, numTracks> sounding {};
        double pos = 0.0;                            // Stelle in der Idee (Ticks, 0..length)
        double expectedHost = -1.0e9;                // erwartete Host-Stelle des nächsten Blocks (absolute Ticks)
        double remaining = 0.0;                      // Loop aus: wie viele Ticks noch zu spielen sind
        bool isRunningA = false, hostMode = false, lastLoop = true;
    };
}
