#pragma once

#include <array>
#include <memory>
#include "Engine.h"
#include "dsp/DspUtil.h"
#include "dsp/WaveBank.h"

// VOX - Vocal Chops, ohne Aufnahmen: eine kleine Sing-Stimme aus Formant-Synthese.
// Quelle: bandbegrenzter Puls ("Stimmbänder", Spektrum fällt wie bei einer Stimme) plus Hauch.
// Fünf Formanten (Resonanzen des Mundraums) formen den Vokal: AH - EH - EE - OH - OO, stufenlos (VOWEL).
// FORMANT verschiebt den Mundraum: tief und dunkel <-> hoch und klein ("hochgepitchte" Chops).
// MOVE: jeder Ton beginnt wie eine gesungene Silbe - kurzer Hauch-Konsonant und ein Gleiten in den Vokal
// ("ya", "wo", "hey"). Bei 0 ist der Vokal sofort da (sauberer Chop), bei 100 % eine deutliche Silbe.
// Links und rechts sind zwei leicht verschiedene Stimmen (Doppelung) - breit, aber monotauglich.
namespace ayx
{
    class VoxEngine final : public Engine
    {
    public:
        static constexpr int numFormants = 5;

        void prepare (float sampleRate) override;
        void reset() override;
        void start (float freqHz, float velocity, const EngineParams&, bool legato) override;
        void render (float* l, float* r, int n, float freqHz, const EngineParams&) noexcept override;
        bool silent() const noexcept override { return false; }

        // Formanten eines Vokals 0..1 (AH -> EH -> EE -> OH -> OO): Frequenz (Hz), Pegel, Bandbreite (Hz)
        static void formants (float vowel, float freq[numFormants], float gain[numFormants], float bw[numFormants]) noexcept;

    private:
        struct Res        // TPT-Bandpass mit Spitze 1
        {
            float a1 = 0.f, a2 = 0.f, a3 = 0.f, k = 0.2f, ic1 = 0.f, ic2 = 0.f;
            void set (float hz, float bwHz, float sr) noexcept;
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
            float phase = 0.f, tilt = 0.f, tilt2 = 0.f, breathLp = 0.f;
            std::array<Res, numFormants> res;
            dsp::Rng noise;
        };

        float sr = 48000.f;
        std::shared_ptr<const dsp::WaveBank> bank;
        std::array<Side, 2> side;
        dsp::Rng rng { 0x2545f491u };
        float age = 1.f;                  // Sekunden seit dem Anschlag (für die Silbe)
        float startVowel = 0.f, consonant = 0.f, consonantDecay = 0.f, jitter = 0.f, jitterTarget = 0.f;
        int jitterCount = 0, coefCount = 0;
        float scoopCents = 0.f;
        float lastVowel = -1.f, lastShift = 1.f, lastF = 1.f;
        std::array<float, numFormants> gains {};
    };
}
