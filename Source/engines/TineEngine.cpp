#include "TineEngine.h"

#include <algorithm>
#include <cmath>

namespace ayx
{
    namespace
    {
        constexpr float ln1000 = 6.907755f;            // -60 dB
        float noteOf (float hz) noexcept { return 69.f + 12.f * std::log2 (std::max (hz, 1.f) / 440.f); }
        float radiusFor (float t60, float sr) noexcept { return std::exp (-ln1000 / (std::max (t60, 0.005f) * sr)); }
        // Steigung des Tonabnehmers in der Ruhelage (für die Pegel-Normierung)
        float slopeAtRest (float a) noexcept { const float d = a * a + 1.f; return 2.f * a / (d * d); }
    }

    float TineEngine::driveFor (float vel, float bark, float freqHz) noexcept
    {
        const float note = noteOf (freqHz);
        float d = (0.22f + 1.05f * vel * vel) * (0.45f + 1.0f * bark);
        d *= std::clamp (1.25f - (note - 48.f) / 64.f, 0.6f, 1.4f);          // tiefe Zungen bellen mehr
        // hohe Töne: weniger Auslenkung, damit die Obertöne unter der halben Abtastrate bleiben
        const float cap = std::clamp (1.75f * std::sqrt (900.f / std::max (freqHz, 30.f)), 0.3f, 1.75f);
        return std::min (d, cap);
    }

    void TineEngine::prepare (float sampleRate)
    {
        sr = sampleRate;
        reset();
    }

    void TineEngine::reset()
    {
        re.fill (0.f); im.fill (0.f);
        damped = false; quiet = true; quietCheck = 0;
        noiseEnv = noiseLp = 0.f;
        lastFreq = 0.f;
        prevP = pickup (0.f, offset);
    }

    void TineEngine::start (float freqHz, float velocity, const EngineParams& p, bool legato)
    {
        if (legato && ! quiet) return;          // Mono-Legato: weiterklingen, Tonhöhe folgt in render()

        baseFreq = std::max (freqHz, 8.f);
        const float note = noteOf (baseFreq);
        const float vel = dsp::clamp01 (velocity);
        const float tone = dsp::clamp01 (p.tineTone + p.velBright * 0.6f);
        const float bark = dsp::clamp01 (p.tineBark);

        const float drive = driveFor (vel, bark, baseFreq);
        offset = offsetFor (bark);

        // Ausklingzeit: tiefe Zungen lang, hohe kurz
        const float T = std::clamp (std::max (0.3f, p.tineDecay) * std::exp2 (-(note - 48.f) / 18.f), 0.3f, 40.f);
        const float fastShare = 0.3f + 0.35f * tone;                              // harter Hammer: mehr kurzer Anteil

        ratio[0] = std::exp2 (-0.4f / 1200.f); rad[0] = radiusFor (0.2f * T, sr);   // Zunge allein minimal tiefer -> lebendiger Anschlag
        ratio[1] = 1.f;                         rad[1] = radiusFor (T, sr);          // Zunge + Klangstab: exakt gestimmt
        re[0] = drive * fastShare;         im[0] = 0.f;
        re[1] = drive * (1.f - fastShare); im[1] = 0.f;

        // Biegeschwingungen der Zunge (linear dazu, das "Ping")
        const float pingAmp = (0.012f + 0.11f * tone) * std::pow (vel, 1.5f);
        const float shortT = std::clamp (0.09f * std::exp2 (-(note - 60.f) / 24.f), 0.02f, 0.2f);
        nOsc = 2;
        re[2] = im[2] = re[3] = im[3] = 0.f;
        const float maxHz = 0.45f * sr;
        if (baseFreq * 6.267f < maxHz)
        {
            ratio[2] = 6.267f; rad[2] = radiusFor (shortT, sr); re[2] = pingAmp; im[2] = 0.f; nOsc = 3;
            if (baseFreq * 17.55f < maxHz) { ratio[3] = 17.55f; rad[3] = radiusFor (shortT * 0.4f, sr); re[3] = pingAmp * 0.35f; im[3] = 0.f; nOsc = 4; }
        }

        // Filzdämpfer (beim Loslassen)
        const float tRel = std::clamp (0.28f - (note - 48.f) * 0.004f, 0.07f, 0.4f);
        for (int k = 0; k < numOsc; ++k) relRad[static_cast<size_t> (k)] = radiusFor (std::min (tRel, k >= 2 ? shortT : tRel), sr);

        // Pegel: Ableitung (ca. Steigung * Auslenkung * Winkelschritt) normieren, Anschlag bleibt hörbar
        const float wd = 2.f * dsp::pi * baseFreq / sr;
        outGain = (0.5f + 0.5f * vel) / (slopeAtRest (offset) * drive * wd + 1.0e-6f) * 0.55f;
        prevP = pickup (0.f, offset);

        // Hammergeräusch
        noiseA = (0.015f + 0.05f * tone) * vel;
        noiseEnv = 1.f;
        noiseCoef = std::exp (-1.f / (0.004f * sr));
        noiseLp = 0.f;

        // leichte Stereo-Verteilung über die Tastatur
        const float pan = std::clamp ((note - 60.f) / 48.f, -0.5f, 0.5f) * 0.25f;
        panL = 1.f - std::max (0.f, pan); panR = 1.f + std::min (0.f, pan);

        startLevel = drive;
        damped = false; quiet = false; quietCheck = 0;
        lastFreq = 0.f;
    }

    void TineEngine::release()
    {
        if (damped) return;
        damped = true;
        for (int k = 0; k < numOsc; ++k) rad[static_cast<size_t> (k)] = std::min (rad[static_cast<size_t> (k)], relRad[static_cast<size_t> (k)]);
        lastFreq = 0.f;    // Rotation neu berechnen
    }

    void TineEngine::setRotation (float freqHz) noexcept
    {
        const float w = 2.f * dsp::pi * freqHz / sr;
        for (int k = 0; k < nOsc; ++k)
        {
            const auto s = static_cast<size_t> (k);
            const float wk = std::min (w * ratio[s], 0.98f * dsp::pi);
            cr[s] = rad[s] * std::cos (wk);
            ci[s] = rad[s] * std::sin (wk);
        }
        lastFreq = freqHz;
    }

    void TineEngine::render (float* l, float* r, int n, float freqHz, const EngineParams&) noexcept
    {
        if (quiet) { std::fill (l, l + n, 0.f); std::fill (r, r + n, 0.f); return; }
        const float f = std::max (freqHz, 8.f);
        if (lastFreq <= 0.f || std::abs (f - lastFreq) > lastFreq * 1.0e-4f) setRotation (f);

        const float a = offset, g = outGain;
        const float lpc = 0.35f;
        for (int i = 0; i < n; ++i)
        {
            // Schwinger drehen
            for (int k = 0; k < nOsc; ++k)
            {
                const auto s = static_cast<size_t> (k);
                const float nr = re[s] * cr[s] - im[s] * ci[s];
                const float ni = re[s] * ci[s] + im[s] * cr[s];
                re[s] = nr; im[s] = ni;
            }
            // Tonabnehmer: Ableitung des nichtlinearen Flusses
            const float x = im[0] + im[1];
            const float u = x - a;
            const float pv = 1.f / (u * u + 1.f);
            float y = (pv - prevP) * g;
            prevP = pv;
            // Ping + Hammer
            y += im[2] * (nOsc > 2 ? 1.f : 0.f) + im[3] * (nOsc > 3 ? 1.f : 0.f);
            noiseLp += lpc * (rng.bi() * noiseEnv - noiseLp);
            noiseEnv *= noiseCoef;
            y += noiseLp * noiseA;
            l[i] = y * panL;
            r[i] = y * panR;
        }

        if (++quietCheck >= 8)
        {
            quietCheck = 0;
            const float e = std::abs (re[0]) + std::abs (im[0]) + std::abs (re[1]) + std::abs (im[1]);
            if (e < startLevel * 2.0e-5f) quiet = true;
        }
    }
}
