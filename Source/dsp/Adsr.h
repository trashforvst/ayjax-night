#pragma once

#include <algorithm>
#include <cmath>

// ADSR-Hüllkurve: Anstieg linear (vom aktuellen Wert aus - kein Sprung beim Neuanschlag),
// Abfall und Ausklingen exponentiell (klingt natürlich). Zeiten in Sekunden = Zeit bis -60 dB des Abstands.
namespace ayx::dsp
{
    class Adsr
    {
    public:
        enum class Stage { Idle, Attack, Decay, Sustain, Release };

        void prepare (float sampleRate) noexcept { sr = sampleRate; reset(); }
        void reset() noexcept { stage = Stage::Idle; v = 0.f; }

        void set (float attackS, float decayS, float sustain, float releaseS) noexcept
        {
            attInc = 1.f / (std::max (0.0005f, attackS) * sr);
            decCoef = coef (decayS);
            sus = std::clamp (sustain, 0.f, 1.f);
            relCoef = coef (releaseS);
        }

        void noteOn() noexcept   { stage = Stage::Attack; }
        void noteOff() noexcept  { if (stage != Stage::Idle) stage = Stage::Release; }

        float next() noexcept
        {
            switch (stage)
            {
                case Stage::Idle: return 0.f;
                case Stage::Attack:
                    v += attInc;
                    if (v >= 1.f) { v = 1.f; stage = Stage::Decay; }
                    break;
                case Stage::Decay:
                    v = sus + (v - sus) * decCoef;
                    if (std::abs (v - sus) < 1.0e-5f) { v = sus; stage = Stage::Sustain; }
                    break;
                case Stage::Sustain:
                    v = sus;
                    if (sus <= 0.f) { stage = Stage::Idle; v = 0.f; }
                    break;
                case Stage::Release:
                    v *= relCoef;
                    if (v < 1.0e-4f) { v = 0.f; stage = Stage::Idle; }
                    break;
            }
            return v;
        }

        float value() const noexcept { return v; }
        bool idle() const noexcept { return stage == Stage::Idle; }
        bool releasing() const noexcept { return stage == Stage::Release; }
        Stage getStage() const noexcept { return stage; }

    private:
        float coef (float seconds) const noexcept { return std::exp (-6.9078f / (std::max (0.0005f, seconds) * sr)); }

        float sr = 48000.f, v = 0.f, attInc = 0.01f, decCoef = 0.99f, sus = 1.f, relCoef = 0.99f;
        Stage stage = Stage::Idle;
    };
}
