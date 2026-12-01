#pragma once

#include <array>
#include "Engine.h"
#include "dsp/DspUtil.h"
#include "dsp/Oscillators.h"

// BELL - glasige, leicht unharmonische Glocken durch FM (Phasenmodulation).
//
//   Modulator (Verhältnis rM, nicht ganzzahlig)  ->  Träger 1 (Grundton)
//                                                 ->  Träger 2 ("Glas-Teilton", höheres unharmonisches Verhältnis, klingt schneller aus)
//   + kurzer gefilterter Rausch-Anschlag
//
// Die Modulationsstärke fällt mit der Zeit ab (hell -> weich), zwei leicht verstimmte Stränge (links/rechts) geben Breite.
// Gegen Aliasing: Die Modulationsstärke wird pro Ton so begrenzt, dass die höchsten hörbaren Seitenbänder unter
// 45 % der Abtastrate bleiben (Carson-Regel). Teiltöne über der Grenze werden ausgeblendet. So kratzen hohe Töne nicht.
namespace ayx
{
    class BellEngine final : public Engine
    {
    public:
        void prepare (float sampleRate) override;
        void reset() override;
        void start (float freqHz, float velocity, const EngineParams&, bool legato) override;
        void render (float* l, float* r, int n, float freqHz, const EngineParams&) noexcept override;
        bool silent() const noexcept override;

        // für Tests: Modulator-Verhältnis bei gegebener Unharmonie
        static float modRatio (float inharm) noexcept;
        static float tineRatio (float inharm) noexcept;

    private:
        struct Strand { float phC = 0.f, phM = 0.f, phT = 0.f; };

        float sr = 48000.f;
        std::array<Strand, 2> strands;
        float vel = 1.f;
        float amp = 0.f, ampT = 0.f;        // Träger 1 / Träger 2 (exponentiell abklingend)
        float idxEnv = 0.f;                 // 1 -> Rest, normiert
        float strike = 0.f;                 // Anschlag-Hüllkurve
        float bp1 = 0.f, bp2 = 0.f;         // Zustand des Anschlag-Resonators
        int rampLeft = 0;                   // weicher Einsatz (1-3 ms), auch beim Legato-Neuanschlag
        float rampGain = 1.f, rampStep = 0.f;
        dsp::Rng rng { 0x2f6b1d3u };
        float coefStrike = 0.99f;

        // pro Abschnitt berechnete Konstanten (nur bei Änderung neu)
        struct Cache
        {
            float f = -1.f, b = -1.f, inharm = -1.f, decay = -1.f, vel = -1.f;
            float i0 = 0.f, rM = 2.f, rT = 2.f, coefA = 1.f, coefT = 1.f, coefI = 1.f;
            float iLim = 0.f, gainC = 1.f, itLim = 0.f, gainT = 1.f;
            float a1 = 0.f, a2 = 0.f, b0 = 0.f, strikeLevel = 0.f;
        } cache;
    };
}
