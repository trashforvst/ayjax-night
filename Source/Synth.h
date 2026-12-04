#pragma once

#include <array>
#include <atomic>
#include <memory>
#include <juce_audio_basics/juce_audio_basics.h>
#include "Params.h"
#include "engines/Engine.h"
#include "dsp/Adsr.h"
#include "dsp/DspUtil.h"
#include "dsp/Effects.h"
#include "dsp/Atmos.h"
#include "dsp/Warp.h"
#include "dsp/Oscillators.h"
#include "dsp/Reverb.h"
#include "dsp/Tape.h"

// Klangerzeugung im Audio-Thread: 16 Stimmen mit je zwei Layern (A/B), MIDI, Glätten aller Parameter,
// LFOs, Effektkette (Tape -> Wobble -> Chorus -> Delay -> Hall mit Shimmer/Reverse), Begrenzer.
// Alles wird in prepare() angelegt; process() fordert keinen Speicher an, sperrt nichts und liest keine Dateien.
namespace ayx
{
    // Song-Information vom Host (oder eigenes Tempo im Standalone)
    struct HostInfo
    {
        double bpm = 140.0;
        bool playing = false;
        bool hasPpq = false;
        double ppq = 0.0;           // Position in Vierteln am Blockanfang
    };

    struct LayerContext
    {
        bool on = true;
        EngineType engine = EngineType::Bell;
        EngineParams ep;
        float layerSemis = 0.f, levelGain = 1.f, pan = 0.f;
        float pitchEnv = 0.f, pitchTime = 0.12f;      // Halbtöne, Sekunden
        float cutoff = 9000.f, reso = 0.1f, fenvAmt = 0.2f, keytrack = 0.5f;
        float att = 0.001f, dec = 1.5f, sus = 1.f, rel = 1.5f;
        float fatt = 0.001f, fdec = 0.7f, fsus = 0.f, frel = 0.9f;
        float lowcut = 20.f;     // Hz, Hochpass 12 dB/Okt. (20 = aus)
        float click = 0.f;       // 0..1, Anschlag-Klick
    };

    // Was jede Stimme pro Abschnitt braucht (geglättete Werte in echten Einheiten)
    struct VoiceContext
    {
        float sr = 48000.f;
        std::array<LayerContext, 2> layer;
        float tuneSemis = 0.f, bendSemis = 0.f;
        float velSens = 0.7f;
        float driftRate = 0.3f, driftPitch = 0.f, driftCutoff = 0.f, driftPan = 0.f;
        float glideSeconds = 0.f;
        float lfoCutOct = 0.f;            // LFO 1 -> Filter (Oktaven)
        float humanize = 0.f;             // 0..1: zufällige Verstimmung pro Ton
        float vibSemis = 0.f;             // VIBRATO: aktuelle Auslenkung (Halbtöne), für alle Stimmen gleich
        float vibDelay = 0.3f;            // Sekunden, bis das Vibrato voll da ist
    };

    class Voice
    {
    public:
        void prepare (float sampleRate, std::uint32_t seed);
        void reset();

        void start (int note, float velocity, const VoiceContext&, bool glideFromCurrent);
        void retrigger (int note, float velocity, const VoiceContext&);     // Mono, nicht legato: neu anschlagen ohne Knack
        void glideTo (int note, const VoiceContext&);                       // Mono, legato: nur Tonhöhe
        void release();
        void steal (int note, float velocity);                              // kurz ausblenden, dann neuer Ton
        void kill();                                                        // kurz ausblenden, dann frei

        // addiert n Proben (n <= 32) nach outL/outR
        void render (float* outL, float* outR, int n, const VoiceContext&) noexcept;

        bool isActive() const noexcept   { return active; }
        bool isReleasing() const noexcept;
        bool isFading() const noexcept   { return fadeLeft > 0; }
        int getNote() const noexcept     { return note; }
        int logicalNote() const noexcept { return pendingNote >= 0 ? pendingNote : note; }
        float getLevel() const noexcept;
        float currentPitch() const noexcept { return pitch; }

        bool held = false, sustained = false;
        std::uint64_t age = 0;

    private:
        struct Layer
        {
            std::array<std::unique_ptr<Engine>, static_cast<size_t> (EngineType::NumTypes)> engines;
            Engine* eng = nullptr;
            EngineType type = EngineType::Bell;
            bool active = false, first = true;
            float penv = 0.f;      // Pitch-Hüllkurve 1 -> 0
            dsp::Adsr amp, filt;
            float a1 = 1.f, a2 = 0.f, a3 = 0.f, k = 1.4f;
            float ic1L = 0.f, ic2L = 0.f, ic1R = 0.f, ic2R = 0.f;
            float gainL = 1.f, gainR = 1.f;
            // LOW CUT: Hochpass (SVF, Butterworth) nach dem Tiefpass
            float h1 = 1.f, h2 = 0.f, h3 = 0.f, hFc = -1.f;
            float hc1L = 0.f, hc2L = 0.f, hc1R = 0.f, hc2R = 0.f;
            // CLICK: kurzes Rauschband zu Beginn jedes Tons
            float clickEnv = 0.f, cLo = 0.f, cHi = 0.f;
            void setCutoff (float hz, float sr) noexcept;
        };

        void begin (int note, float velocity, const VoiceContext&, bool legato);

        float sr = 48000.f;
        std::array<Layer, 2> layers;

        bool active = false;
        int note = 60;
        float vel = 1.f;
        float humanCents = 0.f;
        // Analoge Toleranzen: jede Stimme ist minimal anders (wie Bauteile einer echten Polyphonie),
        // dazu pro Ton eine kleine Filter-Streuung mit HUMANIZE
        float tolPitch = 0.f, tolCut = 0.f, tolEnv = 1.f, noteCut = 0.f;
        float vibFade = 0.f;            // 0 -> 1 nach dem Anschlag (verzögertes Vibrato)
        dsp::Rng rng { 1u };

        float pitch = 60.f, glideFrom = 60.f, glideTarget = 60.f;
        int glideTotal = 0, glidePos = 0;

        int fadeLeft = 0, fadeTotal = 0;
        int pendingNote = -1;
        float pendingVel = 0.f;

        struct Drift
        {
            dsp::Rng rng;
            float phase = 0.f, from = 0.f, to = 0.f;
            float next (float inc) noexcept
            {
                phase += inc;
                while (phase >= 1.f) { phase -= 1.f; from = to; to = rng.bi(); }
                const float t = phase * phase * (3.f - 2.f * phase);
                return from + (to - from) * t;
            }
        };
        Drift driftPitch, driftPan, driftCut;

        std::array<float, 64> tmpL {}, tmpR {};
    };

    class Synth
    {
    public:
        static constexpr int maxVoices = 16;
        static constexpr int chunk = 32;

        Synth();
        void prepare (double sampleRate, int maxBlock);
        void reset();

        // normTargets: alle Parameter normiert (0..1), Makros schon eingerechnet
        void process (float* outL, float* outR, int numSamples, const juce::MidiBuffer& midi, const float* normTargets, const HostInfo& host) noexcept;

        int activeVoices() const noexcept;
        float latencySamples() const noexcept { return tape.latency(); }

        // Ausgang kurz ausblenden (Preset-Wechsel): fadeOut() -> isFadedOut() -> (Parameter setzen) -> fadeIn()
        void fadeOut() noexcept { fadeTarget = 0.f; }
        bool isFadedOut() const noexcept { return fadeGain <= 0.f && fadeTarget <= 0.f; }
        void fadeIn (bool killVoices) noexcept;

        // für Oberfläche/Tests
        std::atomic<float> peakL { 0.f }, peakR { 0.f };
        std::atomic<int> voicesPlaying { 0 };
        float realValue (int p) const noexcept { return real[static_cast<size_t> (p)]; }

    private:
        void handle (const juce::MidiMessage&) noexcept;
        void noteOn (int note, float velocity) noexcept;
        void noteOff (int note) noexcept;
        void setSustain (bool down) noexcept;
        void allNotesOff (bool hard) noexcept;
        void renderChunk (float* l, float* r, int n) noexcept;
        void updateParams (int n, bool snap) noexcept;
        void buildContext() noexcept;
        void advanceLfos (int n) noexcept;
        Voice* findFreeVoice() noexcept;
        Voice* findVictim() noexcept;

        float sr = 48000.f;
        std::array<Voice, maxVoices> voices;
        std::uint64_t ageCounter = 0;

        std::array<int, 32> stack {};
        int stackSize = 0;
        bool monoMode = false;

        bool sustainPedal = false;
        float bendTarget = 0.f, bendNow = 0.f;

        std::array<juce::NormalisableRange<float>, params::Count> ranges;
        std::array<bool, params::Count> continuous {};
        std::array<float, params::Count> normCur {}, normTgt {}, real {};
        bool needSnap = true;
        VoiceContext ctx;
        HostInfo hostInfo;
        int blockPos = 0;

        // LFOs
        dsp::Lfo lfo1, lfo2;

        // Effekte
        dsp::TapeStage tape;
        dsp::Wobble wobble;
        dsp::Chorus chorus;
        dsp::PingPong delay;
        dsp::Reverb reverb;
        dsp::OctaveUp shimmer;
        dsp::Reverser reverser;
        dsp::Atmos atmos;
        dsp::Warp warp;
        // Bass mono: Seitensignal unter ~140 Hz weg (Hochpass 24 dB/Okt., zwei Butterworth-SVF) - tiefe Töne bleiben in der Mitte
        float monoG1 = 0.f, monoG2 = 0.f, monoG3 = 0.f, monoK1 = 1.f, monoK2 = 1.f, monoH1 = 0.f, monoH2 = 0.f, monoH3 = 0.f;
        float ms1a = 0.f, ms2a = 0.f, ms1b = 0.f, ms2b = 0.f;
        double pumpFree = 0.0;          // PUMP ohne Songposition: frei laufender Zähler
        float vibPhase = 0.f;           // VIBRATO (gemeinsame Phase)
        dsp::SoftLimiter limiter;
        dsp::Interp tapeOnI, revOnI, outI, widthI, revWetI, revDryI, shimI, rvsI, lfo2I;
        dsp::Reverb::Params revPrm;
        bool tapeIdle = false, revIdle = false, dlyIdle = false;
        bool fxAsleep = false;
        int quietRun = 0;
        float fadeGain = 1.f, fadeTarget = 1.f;
        struct HighPass { float r = 0.98f, xl = 0.f, yl = 0.f, xr = 0.f, yr = 0.f; };
        std::array<HighPass, 2> revHp {};
        std::array<float, 64> busL {}, busR {}, wetL {}, wetR {}, dryL {}, dryR {}, shL {}, shR {}, rvL {}, rvR {};
    };
}
