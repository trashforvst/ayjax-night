#pragma once

#include <array>
#include <memory>
#include "Engine.h"
#include "dsp/DspUtil.h"
#include "dsp/WaveBank.h"

// AIR - hauchige Stimmen-Fläche (Ooh/Aah).
// Quelle: drei leicht verstimmte Sägezähne (bandbegrenzt, "Stimmbänder") plus Atemrauschen (BREATH),
// durch eine Formant-Filterbank: drei Bandpässe auf den Formanten der Vokale A -> O -> U, stufenlos (VOWEL).
// Links und rechts sind zwei eigene Stimmen (andere Verstimmung, anderes Rauschen) - ein kleiner Chor.
// Langsames, leicht unregelmäßiges Vibrato, das nach dem Anschlag einsetzt (VIBRATO).
namespace ayx
{
    class AirEngine final : public Engine
    {
    public:
        void prepare (float sampleRate) override;
        void reset() override;
        void start (float freqHz, float velocity, const EngineParams&, bool legato) override;
        void render (float* l, float* r, int n, float freqHz, const EngineParams&) noexcept override;
        bool silent() const noexcept override { return false; }

        // Formanten (Hz) für einen Vokal 0..1 (A -> O -> U)
        static void formants (float vowel, float out[3]) noexcept;

    private:
        struct Bp      // TPT-Bandpass, Spitze = 1
        {
            float a1 = 0.f, a2 = 0.f, a3 = 0.f, k = 0.2f, ic1 = 0.f, ic2 = 0.f;
            void set (float hz, float q, float sr) noexcept
            {
                const float g = std::tan (dsp::pi * std::min (hz, 0.45f * sr) / sr);
                k = 1.f / q;
                a1 = 1.f / (1.f + g * (g + k)); a2 = g * a1; a3 = g * a2;
            }
            float run (float v0) noexcept
            {
                const float v3 = v0 - ic2;
                const float v1 = a1 * ic1 + a2 * v3;
                const float v2 = ic2 + a2 * ic1 + a3 * v3;
                ic1 = 2.f * v1 - ic1; ic2 = 2.f * v2 - ic2;
                return k * v1;
            }
            void reset() noexcept { ic1 = ic2 = 0.f; }
        };

        struct Side
        {
            std::array<float, 3> phase {};
            std::array<Bp, 3> bp;
            dsp::Rng noise;
            float breathLp = 0.f;
        };

        float sr = 48000.f;
        std::shared_ptr<const dsp::WaveBank> bank;
        std::array<Side, 2> side;
        float vibPhase = 0.f, vibOnset = 0.f, wander = 0.f, wanderTarget = 0.f;
        int wanderCount = 0;
        dsp::Rng rng { 0x0a1b2c3u };
    };
}
