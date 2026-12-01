#pragma once

#include <array>
#include "Engine.h"
#include "dsp/DspUtil.h"

// KEYS - sauberes Klavier, ohne Samples (modale Synthese).
// Jeder Ton besteht aus bis zu 24 Teiltönen einer steifen Saite (leicht gespreizt: f_n = n f0 sqrt(1 + B n^2)).
// Jeder Teilton klingt auf zwei minimal verstimmten Saiten: eine laute, schneller abklingende und eine leise, lange
// ("Nachklang") - so entsteht der typische zweistufige Ausklang mit leichter Schwebung.
// Der Hammer bestimmt die Helligkeit (TONE + Anschlag) und die Anschlagstelle (1/8 der Saite) die Klangfarbe.
// Dazu ein kurzes, weiches Hammergeräusch. Loslassen dämpft die Saiten ab (Dämpfer), das Pedal hält sie.
//
// Jeder Teilton ist ein gedämpfter komplexer Oszillator (eine Multiplikation pro Probe) - sehr günstig und ohne
// Spiegelfrequenzen, weil nur Teiltöne unterhalb von 0.45 * Abtastrate entstehen.
namespace ayx
{
    class KeysEngine final : public Engine
    {
    public:
        static constexpr int maxPartials = 24;
        static constexpr int maxOsc = maxPartials * 2;

        void prepare (float sampleRate) override;
        void reset() override;
        void start (float freqHz, float velocity, const EngineParams&, bool legato) override;
        void release() override;
        void render (float* l, float* r, int n, float freqHz, const EngineParams&) noexcept override;
        bool silent() const noexcept override { return quiet; }

        // Hilfen für Tests
        static float inharmonicity (float freqHz) noexcept;
        static float partialHz (float f0, int n, float B) noexcept;

    private:
        void setRotation (float freqHz) noexcept;

        float sr = 48000.f;
        int count = 0;                       // aktive Oszillatoren
        float baseFreq = 440.f, lastFreq = 0.f, B = 0.f;
        std::array<float, maxOsc> re {}, im {}, rad {}, ratio {}, gl {}, gr {}, cr {}, ci {};
        bool damped = false, quiet = true;
        int quietCheck = 0;

        // Hammergeräusch
        dsp::Rng rng { 0x6b8b4567u };
        float thumpEnv = 0.f, thumpCoef = 0.f, thumpLp = 0.f, thumpLp2 = 0.f, thumpA = 0.f;
    };
}
