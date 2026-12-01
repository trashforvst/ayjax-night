#pragma once

#include <array>
#include "Engine.h"
#include "dsp/DspUtil.h"

// GRAIN - Texturen aus vielen kleinen Klangkörnern ("granular"), ohne Samples.
// Solange die Taste gehalten wird, entstehen laufend kurze Töne (Körner) mit weichem Fenster,
// jedes mit eigener Tonhöhe, Länge und Stereo-Position. Daraus wird je nach Einstellung
// funkelnder Glitzer, ein dichter Schwarm oder eine schwebende Wolke.
//   DENSITY: wenige einzelne Funken  <->  dichte Wolke (3 bis 60 Körner pro Sekunde)
//   SIZE:    kurz und glitchig (15 ms) <-> lang und weich (900 ms)
//   SPREAD:  alle Körner auf dem Ton  ->  Oktaven  ->  Quinten  ->  schimmernde Mikrotöne
// Jedes Korn ist eine Sinuswelle mit einem Hauch Glas-FM (Obertöne), Spiegelfrequenzen sind ausgeschlossen.
namespace ayx
{
    class GrainEngine final : public Engine
    {
    public:
        static constexpr int maxGrains = 24;

        void prepare (float sampleRate) override;
        void reset() override;
        void start (float freqHz, float velocity, const EngineParams&, bool legato) override;
        void render (float* l, float* r, int n, float freqHz, const EngineParams&) noexcept override;
        bool silent() const noexcept override { return false; }

        // Tonhöhen-Verhältnis eines Korns für SPREAD 0..1 und eine Zufallszahl 0..1 (für Tests öffentlich)
        static float pitchRatio (float spread, float u, float u2) noexcept;

    private:
        struct Grain
        {
            bool on = false;
            float phase = 0.f, mod = 0.f, ratio = 1.f, pos = 0.f, posInc = 0.f, amp = 0.f, gl = 0.f, gr = 0.f, fm = 0.f;
        };

        void spawn (const EngineParams&, bool first) noexcept;

        float sr = 48000.f, vel = 1.f;
        std::array<Grain, maxGrains> grains {};
        dsp::Rng rng { 0x1b873593u };
        float untilNext = 0.f;
    };
}
