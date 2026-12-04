#pragma once

#include <array>
#include <cstdint>
#include <juce_audio_basics/juce_audio_basics.h>
#include "dsp/DspUtil.h"

// ARP: spielt gehaltene Noten (nach Scale Lock und Akkord) nacheinander im Takt - der typische Trance-Arpeggio.
// Läuft nach dem NoteProcessor; aus = Noten gehen unverändert durch.
// Takt: im Host an der Songposition ausgerichtet, sonst frei ab der ersten Taste (mit dem eigenen Tempo).
// Kein Speicher im Audio-Thread; höchstens 32 gehaltene Noten.
namespace ayx::music
{
    class Arpeggiator
    {
    public:
        enum Mode { Up = 0, Down, UpDown, Random, Played, NumModes };

        struct Settings
        {
            bool on = false;
            int mode = Up;
            double stepBeats = 0.25;     // Länge eines Schritts in Vierteln (1/16 = 0.25)
            int octaves = 1;             // 1..3
            float gate = 0.6f;           // Anteil des Schritts, den eine Note klingt (0.05..1)
            double bpm = 120.0;
            bool hostSync = false;       // true = ppq gilt
            double ppq = 0.0;            // Songposition am Blockanfang
        };

        void prepare (double sampleRate) { sr = sampleRate; reset(); }
        void reset() noexcept;
        // out wird geleert und gefüllt; Nicht-Noten-Ereignisse gehen durch
        void process (const juce::MidiBuffer& in, juce::MidiBuffer& out, int numSamples, const Settings&) noexcept;
        int heldCount() const noexcept { return numHeld; }

    private:
        struct Held { int note; float vel; int order; };
        void addHeld (int note, float vel) noexcept;
        void removeHeld (int note) noexcept;
        int sequenceLength (const Settings&) const noexcept;
        int noteAt (int index, const Settings&) noexcept;
        void stopCurrent (juce::MidiBuffer& out, int pos) noexcept;

        double sr = 48000.0;
        std::array<Held, 32> held {};
        int numHeld = 0, orderCounter = 0;
        bool wasOn = false;
        int step = 0;                        // Zähler der gespielten Schritte
        double samplesToStep = 0.0;          // frei laufend: Samples bis zum nächsten Schritt
        int current = -1;                    // gerade klingende Arp-Note
        double offIn = -1.0;                 // Samples bis zu ihrem Note-Off (-1 = keins geplant)
        float lastVel = 0.8f;
        dsp::Rng rng { 0x5eed1234u };
    };
}
