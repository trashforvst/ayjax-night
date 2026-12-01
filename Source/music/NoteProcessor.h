#pragma once

#include <array>
#include <cstdint>
#include <juce_audio_basics/juce_audio_basics.h>
#include "dsp/DspUtil.h"

// Spielhilfen vor der Klangerzeugung (Audio-Thread, ohne Speicheranforderung):
//   SCALE LOCK: jede Note auf die Tonart ziehen
//   CHORD: eine Taste spielt einen Akkord, STRUM verzögert die Akkordtöne nacheinander
//   HUMANIZE: kleine Zufallsschwankung von Timing und Anschlag (die Stimmung schwankt in der Stimme selbst)
// Note-Offs gehören immer zu den Noten, die eine Taste ausgelöst hat - auch wenn sich Einstellungen dazwischen ändern.
// Fallen zwei Tasten auf dieselbe Note, zählt ein Zähler mit: die Note endet erst, wenn beide losgelassen sind.
namespace ayx::music
{
    class NoteProcessor
    {
    public:
        struct Settings
        {
            bool scaleOn = false;
            int root = 0, scaleType = 0, chord = 0;
            float strumMs = 0.f, humanize = 0.f;
        };

        void prepare (double sampleRate);
        void reset();

        // out wird geleert und gefüllt (muss vorher genug Platz haben: ensureSize)
        void process (const juce::MidiBuffer& in, juce::MidiBuffer& out, int numSamples, const Settings&) noexcept;

        int pendingCount() const noexcept { return numPending; }

    private:
        struct Pending { std::int64_t time; int note; float vel; bool on; };
        void schedule (std::int64_t time, int note, float vel, bool on) noexcept;
        void inputOn (std::int64_t t, int note, float vel, const Settings&) noexcept;
        void inputOff (std::int64_t t, int note) noexcept;
        void panic (juce::MidiBuffer& out, int pos) noexcept;

        double sr = 48000.0;
        std::int64_t now = 0;
        std::array<Pending, 512> pending {};
        int numPending = 0;
        std::array<std::array<int, 8>, 128> outNotes {};
        std::array<int, 128> outCount {}, refCount {};
        std::array<std::int64_t, 128> lastOn {};
        dsp::Rng rng { 0xc0ffeeu };
    };
}
