#include "VoxEngine.h"

#include <algorithm>
#include <cmath>

namespace ayx
{
    namespace
    {
        // Formanten einer hellen Stimme (Hz, dB, Bandbreite Hz) für AH, EH, EE, OH, OO.
        // Die oberen Formanten sind gegenüber Lehrbuchwerten etwas angehoben: luftiger, "produzierter" Klang.
        constexpr float vF[5][5]  = { { 800.f, 1150.f, 2900.f, 3900.f, 4950.f },
                                      { 350.f, 2000.f, 2800.f, 3600.f, 4950.f },
                                      { 270.f, 2140.f, 2950.f, 3900.f, 4950.f },
                                      { 450.f,  800.f, 2830.f, 3800.f, 4950.f },
                                      { 325.f,  700.f, 2700.f, 3800.f, 4950.f } };
        constexpr float vDb[5][5] = { { 0.f,  -5.f, -20.f, -16.f, -30.f },
                                      { 0.f, -14.f, -12.f, -26.f, -36.f },
                                      { 0.f, -10.f, -18.f, -20.f, -32.f },
                                      { 0.f,  -8.f, -20.f, -22.f, -36.f },
                                      { 0.f, -12.f, -28.f, -32.f, -42.f } };
        constexpr float vBw[5][5] = { { 80.f,  90.f, 120.f, 130.f, 140.f },
                                      { 60.f, 100.f, 120.f, 150.f, 200.f },
                                      { 60.f,  90.f, 100.f, 120.f, 120.f },
                                      { 70.f,  80.f, 100.f, 130.f, 135.f },
                                      { 50.f,  60.f, 170.f, 180.f, 200.f } };
    }

    void VoxEngine::Res::set (float hz, float bwHz, float sr) noexcept
    {
        const float f = std::min (hz, 0.45f * sr);
        const float g = std::tan (dsp::pi * f / sr);
        k = std::max (0.02f, bwHz / std::max (f, 1.f));          // 1/Q
        a1 = 1.f / (1.f + g * (g + k)); a2 = g * a1; a3 = g * a2;
    }

    void VoxEngine::formants (float vowel, float freq[numFormants], float gain[numFormants], float bw[numFormants]) noexcept
    {
        const float v = dsp::clamp01 (vowel) * 4.f;
        const int i0 = std::min (3, static_cast<int> (v));
        const float t = v - static_cast<float> (i0);
        for (int f = 0; f < numFormants; ++f)
        {
            freq[f] = vF[i0][f] * std::pow (vF[i0 + 1][f] / vF[i0][f], t);
            gain[f] = dsp::dbToGain (dsp::lerp (vDb[i0][f], vDb[i0 + 1][f], t));
            bw[f] = dsp::lerp (vBw[i0][f], vBw[i0 + 1][f], t);
        }
    }

    void VoxEngine::prepare (float sampleRate)
    {
        sr = sampleRate;
        bank = dsp::WaveBank::get (sampleRate);
        side[0].noise = dsp::Rng (0x5eed01u);
        side[1].noise = dsp::Rng (0x5eed02u);
        reset();
    }

    void VoxEngine::reset()
    {
        for (auto& s : side)
        {
            s.phase = 0.f; s.tilt = s.tilt2 = s.breathLp = 0.f;
            for (auto& r : s.res) r.reset();
        }
        age = 1.f; consonant = 0.f; jitter = jitterTarget = 0.f; jitterCount = 0; coefCount = 0; scoopCents = 0.f;
        lastVowel = -1.f; lastShift = 1.f; lastF = 1.f;
    }

    void VoxEngine::start (float, float velocity, const EngineParams& p, bool legato)
    {
        const float move = dsp::clamp01 (p.voxMove);
        if (legato)
        {
            // gebundener Ton: neue Silbe ohne neuen Einsatz - nur ein kleines Gleiten im Vokal
            startVowel = dsp::clamp01 (p.voxVowel + (rng.uni() < 0.5f ? -0.12f : 0.12f) * move);
            age = 0.f;
            scoopCents = 0.f;
            return;
        }
        for (auto& s : side)
        {
            s.phase = rng.uni();
            for (auto& r : s.res) r.reset();
            s.tilt = s.tilt2 = 0.f;
        }
        const float v = dsp::clamp01 (p.voxVowel);
        const float dir = v > 0.5f ? -1.f : 1.f;
        startVowel = dsp::clamp01 (v + dir * (0.22f + 0.22f * rng.uni()) * move);
        consonant = move * (0.5f + 0.5f * dsp::clamp01 (velocity));
        consonantDecay = std::exp (-1.f / ((0.012f + 0.02f * move) * sr));
        scoopCents = -70.f * move;
        age = 0.f;
        coefCount = 0;
        lastVowel = -1.f;            // Koeffizienten beim nächsten Abschnitt sicher neu
    }

    void VoxEngine::render (float* l, float* r, int n, float freqHz, const EngineParams& p) noexcept
    {
        const float move = dsp::clamp01 (p.voxMove);
        const float target = dsp::clamp01 (p.voxVowel);
        // FORMANT: Mundraum kleiner (hoch) oder größer (tief); dazu folgen die Formanten der Tonhöhe ein wenig
        // (wie bei gepitchten Chops), damit hohe Töne nicht "dumpf" klingen
        const float shift = std::exp2 ((dsp::clamp01 (p.voxFormant) - 0.5f) * 1.1f)
                          * std::clamp (std::pow (std::max (freqHz, 20.f) / 260.f, 0.28f), 0.82f, 1.6f);
        const float glideTau = 0.05f + 0.12f * move;
        const float dt = 1.f / sr;

        // Formant-Koeffizienten: nur neu berechnen, wenn sich Vokal, Formant oder Tonhöhe merklich bewegen
        // (während der Silbe also laufend, bei gehaltenen Tönen fast nie - spart Rechenzeit)
        float* ga = gains.data();
        const float vowelNow = target + (startVowel - target) * std::exp (-age / glideTau);
        if (std::abs (vowelNow - lastVowel) > 0.002f || std::abs (shift / lastShift - 1.f) > 0.002f || std::abs (freqHz / lastF - 1.f) > 0.003f)
        {
            lastVowel = vowelNow; lastShift = shift; lastF = freqHz;
            float fr[numFormants], bw[numFormants];
            formants (vowelNow, fr, ga, bw);
            // F1 nie unter den Grundton (Sänger öffnen den Mund bei hohen Tönen)
            fr[0] = std::max (fr[0] * shift, freqHz * 1.15f);
            for (int s = 0; s < 2; ++s)
            {
                const float sideShift = s == 0 ? 1.f : 1.035f;
                for (int f = 0; f < numFormants; ++f)
                    // Bandbreite wächst mit der Tonhöhe: hohe Töne "pumpen" sonst, wenn ein Oberton über eine schmale Resonanz läuft
                    side[static_cast<size_t> (s)].res[static_cast<size_t> (f)].set ((f == 0 ? fr[0] : fr[f] * shift) * sideShift,
                                                                                      std::max (bw[f] * (0.8f + 0.4f * shift), freqHz * 0.45f), sr);
            }
        }

        // langsame, winzige Unruhe der Tonhöhe (lebendige Stimme), Einschleifen am Anfang
        if (++jitterCount >= 48) { jitterCount = 0; jitterTarget = rng.bi() * 1.5f; }
        jitter += (jitterTarget - jitter) * 0.02f;
        const float scoop = scoopCents * std::exp (-age / 0.06f);
        const float f0 = std::max (20.f, freqHz) * std::exp2 ((scoop + jitter) / 1200.f);

        const float tiltC = 1.f - std::exp (-dsp::twoPi * std::max (700.f, 2.2f * f0) / sr);
        // tiefe Töne liegen unter den Formanten und wären viel leiser: ausgleichen
        const float comp = std::clamp (std::pow (523.f / f0, 0.5f), 0.55f, 2.6f);
        const float breathC = 1.f - std::exp (-dsp::twoPi * 6000.f / sr);
        const float breath = 0.22f;                 // Hauch durch die Formanten
        const float air = 0.035f;                   // feine Luft über 6 kHz (produzierter, offener Klang)

        for (int s = 0; s < 2; ++s)
        {
            auto& sd = side[static_cast<size_t> (s)];
            const float inc = f0 / sr;          // beide Seiten gleich gestimmt (verstimmt würden sie hörbar schweben)
            const int lev = bank->levelFor (f0);
            float cons = consonant;
            float* out = s == 0 ? l : r;
            for (int i = 0; i < n; ++i)
            {
                // Stimmbänder: Säge, zweimal sanft gefiltert (Spektrum fällt wie bei einer Stimme)
                const float saw = bank->read (dsp::WaveBank::Saw, lev, sd.phase);
                sd.tilt += tiltC * (saw - sd.tilt);
                sd.tilt2 += tiltC * (sd.tilt - sd.tilt2);
                const bool open = sd.phase < 0.55f;
                sd.phase += inc;
                if (sd.phase >= 1.f) sd.phase -= 1.f;
                // Hauch: im Takt der Stimmbänder, plus Konsonant am Anfang der Silbe
                const float nz = sd.noise.bi();
                sd.breathLp += breathC * (nz - sd.breathLp);
                const float hiss = nz - sd.breathLp;                       // hochpass: Zischlaut
                const float src = sd.tilt2 * 3.f + sd.breathLp * breath * (open ? 1.f : 0.45f) + hiss * cons * 0.6f;
                cons *= consonantDecay;
                float y = 0.f;
                for (int f = 0; f < numFormants; ++f) y += sd.res[static_cast<size_t> (f)].run (src) * ga[f];
                out[i] = (y * 1.4f * comp + hiss * (cons * 0.25f + air * (open ? 1.f : 0.5f))) * 0.42f;
            }
            if (s == 1) consonant = cons;
        }
        // Doppelung: beide Stimmen auf beiden Seiten, unterschiedlich gewichtet
        for (int i = 0; i < n; ++i)
        {
            const float a = l[i], b = r[i];
            l[i] = 0.68f * a + 0.32f * b;
            r[i] = 0.32f * a + 0.68f * b;
        }
        age += static_cast<float> (n) * dt;
    }
}
