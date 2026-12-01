#include "KeysEngine.h"

#include <algorithm>
#include <cmath>

namespace ayx
{
    namespace
    {
        constexpr float strikePos = 1.f / 8.3f;        // Anschlagstelle (Bruchteil der Saitenlänge)
        constexpr float ln1000 = 6.907755f;            // -60 dB

        float noteOf (float hz) noexcept { return 69.f + 12.f * std::log2 (std::max (hz, 1.f) / 440.f); }
    }

    float KeysEngine::inharmonicity (float freqHz) noexcept
    {
        // Diskant steifer als Bass (wie beim Flügel), sanft begrenzt
        return std::clamp (1.2e-4f * std::exp2 ((noteOf (freqHz) - 60.f) / 15.f), 2.0e-5f, 8.0e-3f);
    }

    float KeysEngine::partialHz (float f0, int n, float b) noexcept
    {
        const float fn = static_cast<float> (n);
        return fn * f0 * std::sqrt (1.f + b * fn * fn);
    }

    void KeysEngine::prepare (float sampleRate)
    {
        sr = sampleRate;
        reset();
    }

    void KeysEngine::reset()
    {
        count = 0;
        re.fill (0.f); im.fill (0.f);
        damped = false; quiet = true; quietCheck = 0;
        thumpEnv = thumpLp = thumpLp2 = 0.f;
        lastFreq = 0.f;
    }

    void KeysEngine::start (float freqHz, float velocity, const EngineParams& p, bool legato)
    {
        if (legato && ! quiet) return;          // Mono-Legato: weiterklingen, Tonhöhe folgt in render()

        B = inharmonicity (std::max (freqHz, 8.f));
        // gespreizte Teiltöne: der Grundton selbst soll genau stimmen
        baseFreq = std::max (freqHz, 8.f) / std::sqrt (1.f + B);
        const float note = noteOf (baseFreq);
        const float vel = dsp::clamp01 (velocity);
        const float tone = dsp::clamp01 (p.keysTone + p.velBright);
        const float warm = dsp::clamp01 (p.keysWarm);

        // Hammer: weicher Filz -> wenige Obertöne, harter Anschlag -> viele
        const float nc = 1.6f + 16.f * tone * (0.3f + 0.7f * vel);
        // Ausklingzeit des Grundtons: tiefe Töne lang, hohe kurz
        const float tBase = std::clamp (std::max (0.2f, p.keysDecay) * std::exp2 (-(note - 48.f) / 16.f), 0.35f, 45.f);
        const float maxHz = std::min (0.45f * sr, 16000.f);
        const float detCents = 0.12f + 1.8f * warm;                  // Schwebung der zwei Saiten
        const float d1 = std::exp2 (-0.5f * detCents / 1200.f), d2 = std::exp2 (0.5f * detCents / 1200.f);
        // leichte Stereo-Verteilung über die Tastatur (Bass links, Diskant rechts) - monotauglich
        const float pan = std::clamp ((note - 60.f) / 48.f, -0.5f, 0.5f) * 0.3f;

        float amps[maxPartials] {};
        float sum = 0.f;
        int np = 0;
        for (int k = 1; k <= maxPartials; ++k)
        {
            const float fk = partialHz (baseFreq, k, B);
            if (fk * d2 > maxHz) break;
            const float kk = static_cast<float> (k);
            float a = 1.f / (1.f + (kk / nc) * (kk / nc)) / std::pow (kk, 0.6f);
            a *= 0.15f + 0.85f * std::abs (std::sin (dsp::pi * kk * strikePos));
            if (k == 1 && baseFreq < 110.f) a *= 0.55f + 0.45f * baseFreq / 110.f;      // Bass: Grundton schwächer als die Obertöne
            amps[k - 1] = a;
            sum += a;
            np = k;
        }
        if (np == 0) { count = 0; quiet = true; return; }
        const float norm = 1.0f / sum;

        count = 0;
        for (int k = 1; k <= np; ++k)
        {
            const float fk = partialHz (baseFreq, k, B);
            const float kk = static_cast<float> (k);
            const float t1 = tBase / (1.f + 0.03f * (kk - 1.f) + std::pow (fk / 2600.f, 1.6f));
            const float a = amps[k - 1] * norm;
            // Saite 1: laut, schneller Ausklang
            auto put = [this] (float ratioV, float amp, float t60, float gL, float gR)
            {
                const auto i = static_cast<size_t> (count++);
                ratio[i] = ratioV;
                rad[i] = std::exp (-ln1000 / (std::max (0.02f, t60) * sr));
                re[i] = amp; im[i] = 0.f;            // Sinus-Phase 0: beginnt bei null
                gl[i] = gL; gr[i] = gR;
            };
            const float r0 = fk / (baseFreq * std::sqrt (1.f + B));       // Verhältnis zur gespielten Frequenz
            put (r0 * d1, a * 0.82f, t1, 1.f - pan, 1.f + pan);
            put (r0 * d2, a * 0.30f, t1 * 2.8f, 1.f - pan * 0.4f + 0.06f, 1.f + pan * 0.4f - 0.06f);
        }
        lastFreq = 0.f;
        setRotation (freqHz);
        damped = false; quiet = false; quietCheck = 0;

        // Hammergeräusch: kurzer, weicher Stoß
        thumpEnv = 1.f;
        thumpA = 0.06f * (0.3f + 0.7f * vel) * (0.5f + tone);
        thumpCoef = std::exp (-1.f / (0.007f * sr));
        thumpLp = thumpLp2 = 0.f;
    }

    void KeysEngine::release()
    {
        if (damped || count == 0) return;
        damped = true;
        // Dämpfer: Bass klingt etwas länger nach, hohe Teiltöne verstummen zuerst
        const float note = noteOf (baseFreq);
        const float tRel = std::clamp (0.45f - (note - 40.f) * 0.006f, 0.12f, 0.6f);
        for (int i = 0; i < count; ++i)
        {
            const auto s = static_cast<size_t> (i);
            const float t = tRel / (1.f + 0.04f * ratio[s]);
            rad[s] = std::min (rad[s], std::exp (-ln1000 / (t * sr)));
        }
        lastFreq = 0.f;          // Rotation neu berechnen
    }

    void KeysEngine::setRotation (float freqHz) noexcept
    {
        const float lim = 0.9f * dsp::pi;
        for (int i = 0; i < count; ++i)
        {
            const auto s = static_cast<size_t> (i);
            const float w = dsp::twoPi * freqHz * ratio[s] / sr;
            if (w >= lim) { cr[s] = 0.f; ci[s] = 0.f; re[s] = im[s] = 0.f; continue; }   // nur bei extremem Bend: Teilton aus
            cr[s] = rad[s] * std::cos (w);
            ci[s] = rad[s] * std::sin (w);
        }
        lastFreq = freqHz;
    }

    void KeysEngine::render (float* l, float* r, int n, float freqHz, const EngineParams&) noexcept
    {
        if (quiet || count == 0)
        {
            std::fill (l, l + n, 0.f); std::fill (r, r + n, 0.f);
            return;
        }
        if (std::abs (freqHz - lastFreq) > 1.0e-4f * freqHz) setRotation (freqHz);

        const int c = count;
        float* RE = re.data(); float* IM = im.data();
        const float* CR = cr.data(); const float* CI = ci.data();
        const float* GL = gl.data(); const float* GR = gr.data();
        const float lpC = 1.f - std::exp (-dsp::twoPi * std::min (2500.f, 0.4f * sr) / sr);
        for (int i = 0; i < n; ++i)
        {
            for (int k = 0; k < c; ++k)           // unabhängige Oszillatoren: der Compiler vektorisiert das
            {
                const float a = RE[k], b = IM[k];
                RE[k] = a * CR[k] - b * CI[k];
                IM[k] = a * CI[k] + b * CR[k];
            }
            float accL = 0.f, accR = 0.f;
            for (int k = 0; k < c; ++k) { accL += IM[k] * GL[k]; accR += IM[k] * GR[k]; }

            float th = 0.f;
            if (thumpEnv > 1.0e-4f)
            {
                thumpLp += lpC * (rng.bi() - thumpLp);
                thumpLp2 += lpC * (thumpLp - thumpLp2);
                th = thumpLp2 * thumpEnv * thumpA;
                thumpEnv *= thumpCoef;
            }
            l[i] = accL + th;
            r[i] = accR + th;
        }

        if (++quietCheck >= 8)
        {
            quietCheck = 0;
            float e = 0.f;
            for (int k = 0; k < c; ++k) e += std::abs (RE[k]) + std::abs (IM[k]);
            if (e < 2.0e-5f && thumpEnv < 1.0e-4f) quiet = true;
        }
    }
}
