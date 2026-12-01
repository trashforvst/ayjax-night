#include "BellEngine.h"

#include <algorithm>
#include <cmath>

namespace ayx
{
    namespace
    {
        constexpr float detuneL = 0.99798f;     // -3.5 Cent
        constexpr float detuneR = 1.00202f;     // +3.5 Cent
        constexpr float residual = 0.12f;       // Rest der Modulationsstärke nach dem Anschlag
    }

    float BellEngine::modRatio (float inharm) noexcept
    {
        // 0 = 2.0 (hohl, ungerade Obertöne) ... 0.5 = 3.4 (klassische Glocke) ... 1 = 5.0 (metallisch). Nie unter 2: kein Teilton unter dem Grundton.
        return 2.f + 3.f * std::pow (dsp::clamp01 (inharm), 1.1f);
    }

    float BellEngine::tineRatio (float inharm) noexcept
    {
        return 2.03f + 2.2f * dsp::clamp01 (inharm);
    }

    void BellEngine::prepare (float sampleRate)
    {
        sr = sampleRate;
        coefStrike = std::exp (-6.9078f / (0.035f * sr));
        cache = {};
        (void) dsp::SineTable::get();
        reset();
    }

    void BellEngine::reset()
    {
        for (auto& s : strands) s = {};
        amp = ampT = idxEnv = strike = 0.f;
        bp1 = bp2 = 0.f;
        rampLeft = 0; rampGain = 1.f; rampStep = 0.f;
    }

    void BellEngine::start (float, float velocity, const EngineParams&, bool legato)
    {
        vel = std::clamp (velocity, 0.f, 1.f);
        const float oldAmp = amp;

        if (! legato || amp < 1.0e-3f)
        {
            for (auto& s : strands) s = {};         // Phase 0: der Ton beginnt bei 0, kein Knack
            bp1 = bp2 = 0.f;
            rampGain = 0.f;
            rampLeft = std::max (1, static_cast<int> (0.0008f * sr));
            rampStep = 1.f / static_cast<float> (rampLeft);
        }
        else
        {
            // Mono-Neuanschlag: Phasen laufen weiter, Lautstärke gleitet vom alten Stand hoch
            rampGain = std::min (1.f, oldAmp);
            rampLeft = std::max (1, static_cast<int> (0.003f * sr));
            rampStep = (1.f - rampGain) / static_cast<float> (rampLeft);
        }

        amp = 1.f;
        ampT = 1.f;
        idxEnv = 1.f;
        strike = 1.f;
    }

    void BellEngine::render (float* l, float* r, int n, float freqHz, const EngineParams& p) noexcept
    {
        const auto& sine = dsp::SineTable::get();
        constexpr float invTwoPi = 1.f / dsp::twoPi;

        const float f = std::max (5.f, freqHz);
        const float b = dsp::clamp01 (p.bellBright + p.velBright);

        // Konstanten nur neu rechnen, wenn sich etwas geändert hat (spart pro Stimme viele pow/exp)
        if (std::abs (f - cache.f) > 1.0e-4f * f || std::abs (b - cache.b) > 1.0e-5f || std::abs (p.bellInharm - cache.inharm) > 1.0e-5f
            || std::abs (p.bellDecay - cache.decay) > 1.0e-5f || std::abs (vel - cache.vel) > 1.0e-6f)
        {
            cache.f = f; cache.b = b; cache.inharm = p.bellInharm; cache.decay = p.bellDecay; cache.vel = vel;
            cache.i0 = (0.25f + 5.5f * std::pow (b, 1.4f)) * (0.6f + 0.4f * vel);
            cache.rM = modRatio (p.bellInharm);
            cache.rT = tineRatio (p.bellInharm);
            const float t60 = std::max (0.05f, p.bellDecay) * std::clamp (std::pow (261.6f / f, 0.35f), 0.25f, 2.5f);
            cache.coefA = std::exp (-6.9078f / (t60 * sr));
            cache.coefT = std::exp (-6.9078f / (0.35f * t60 * sr));
            cache.coefI = std::exp (-6.9078f / (std::clamp (0.3f * t60, 0.12f, 3.f) * sr));

            // Bandbegrenzung (Carson + Reserve): höchstes nennenswertes Seitenband f * (1 + (I + 3) * rM) < 0.45 * fs
            const float nyq = 0.45f * sr;
            const float fMax = f * detuneR;
            cache.iLim = std::max (0.f, (nyq - fMax) / (cache.rM * fMax) - 3.f);
            cache.gainC = std::clamp ((nyq - fMax) / (0.05f * sr), 0.f, 1.f);
            const float fT = fMax * cache.rT;
            cache.itLim = std::max (0.f, (nyq - fT) / (cache.rM * fMax) - 2.5f);
            cache.gainT = std::clamp ((nyq - fT) / (0.05f * sr), 0.f, 1.f);

            // Anschlag: Resonator um das 5-fache des Grundtons (begrenzt), Güte ~2
            const float fS = std::clamp (f * 5.f, 1200.f, 0.3f * sr);
            const float R = std::exp (-dsp::pi * (fS / 2.f) / sr);
            cache.a1 = 2.f * R * std::cos (dsp::twoPi * fS / sr);
            cache.a2 = R * R;
            cache.b0 = (1.f - cache.a2) * 0.5f;
            cache.strikeLevel = 0.5f * (0.25f + b) * vel;
        }

        const float i0 = cache.i0, rM = cache.rM, rT = cache.rT;
        const float coefA = cache.coefA, coefT = cache.coefT, coefI = cache.coefI;
        const float coefS = coefStrike;
        const float iLim = cache.iLim, gainC = cache.gainC, itLim = cache.itLim, gainT = cache.gainT;
        const float a1 = cache.a1, a2 = cache.a2, b0 = cache.b0, strikeLevel = cache.strikeLevel;
        const float incC[2] = { f * detuneL / sr, f * detuneR / sr };

        for (int i = 0; i < n; ++i)
        {
            idxEnv = residual + (idxEnv - residual) * coefI;
            const float iNow = i0 * idxEnv;
            const float ic = std::min (iNow, iLim) * invTwoPi;
            const float it = std::min (iNow * 0.3f, itLim) * invTwoPi;
            const float gc = 0.30f * amp * gainC, gt = 0.26f * ampT * gainT;

            float out[2];
            for (int s = 0; s < 2; ++s)
            {
                auto& st = strands[static_cast<size_t> (s)];
                const float m = sine (st.phM);
                out[s] = gc * sine (st.phC + ic * m) + gt * sine (st.phT + it * m);
                st.phC += incC[s];          if (st.phC >= 1.f) st.phC -= 1.f;
                st.phM += incC[s] * rM;     if (st.phM >= 1.f) st.phM -= dsp::fastFloor (st.phM);
                st.phT += incC[s] * rT;     if (st.phT >= 1.f) st.phT -= dsp::fastFloor (st.phT);
            }

            float sOut = 0.f;
            if (strike > 1.0e-5f)
            {
                const float y = b0 * rng.bi() + a1 * bp1 - a2 * bp2;
                bp2 = bp1; bp1 = y;
                sOut = y * strike * strikeLevel;
                strike *= coefS;
            }
            else strike = 0.f;

            if (rampLeft > 0) { rampGain += rampStep; if (--rampLeft == 0) rampGain = 1.f; }

            // Stränge teilweise gemischt: breit, aber monotauglich (kein tiefes Auslöschen in der Summe)
            l[i] = (0.72f * out[0] + 0.28f * out[1] + sOut) * rampGain;
            r[i] = (0.28f * out[0] + 0.72f * out[1] + sOut) * rampGain;

            amp *= coefA;
            ampT *= coefT;
        }
    }

    bool BellEngine::silent() const noexcept
    {
        return amp < 1.0e-4f && ampT < 1.0e-4f && strike < 1.0e-4f;
    }
}
