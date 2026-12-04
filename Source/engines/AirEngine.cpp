#include "AirEngine.h"

#include <algorithm>
#include <cmath>

namespace ayx
{
    namespace
    {
        // Formanten (Hz) und relative Pegel der Vokale A, O, U (gemittelte Chor-Werte)
        constexpr float vowelF[3][3] = { { 800.f, 1150.f, 2900.f }, { 450.f, 800.f, 2830.f }, { 325.f, 700.f, 2530.f } };
        // dritter Formant breiter (Q 6 statt 11) und dafür leiser: kein pfeifender, stechender Ton um 2.7 kHz
        constexpr float formantGain[3] = { 1.f, 0.55f, 0.11f };
        constexpr float formantQ[3] = { 5.f, 7.f, 6.f };
        constexpr float detune[2][3] = { { -7.f, 0.f, 7.f }, { -5.f, 0.f, 5.f } };      // Cent je Säge, links / rechts (symmetrisch: Mitte = richtige Stimmung)
    }

    void AirEngine::formants (float vowel, float out[3]) noexcept
    {
        const float v = dsp::clamp01 (vowel) * 2.f;
        const int i0 = std::min (1, static_cast<int> (v));
        const float t = v - static_cast<float> (i0);
        for (int f = 0; f < 3; ++f)     // logarithmisch zwischen den Vokalen
            out[f] = vowelF[i0][f] * std::pow (vowelF[i0 + 1][f] / vowelF[i0][f], t);
    }

    void AirEngine::prepare (float sampleRate)
    {
        sr = sampleRate;
        bank = dsp::WaveBank::get (sampleRate);
        side[0].noise = dsp::Rng (0x13579bu);
        side[1].noise = dsp::Rng (0x2468aceu);
        reset();
    }

    void AirEngine::reset()
    {
        for (auto& s : side)
        {
            s.phase.fill (0.f);
            for (auto& b : s.bp) b.reset();
            s.breathLp = 0.f;
        }
        vibPhase = 0.f; vibOnset = 0.f; wander = wanderTarget = 0.f;
    }

    void AirEngine::start (float, float, const EngineParams&, bool legato)
    {
        if (! legato)
        {
            for (auto& s : side) for (auto& ph : s.phase) ph = rng.uni();
            vibOnset = 0.f;
            vibPhase = rng.uni();
        }
    }

    void AirEngine::render (float* l, float* r, int n, float freqHz, const EngineParams& p) noexcept
    {
        const auto& sine = dsp::SineTable::get();
        const float breath = dsp::clamp01 (p.airBreath);
        const float vib = dsp::clamp01 (p.airVibrato);

        // Vibrato: setzt nach ~0.4 s ein, Tempo wandert leicht (4.6..5.8 Hz), Tiefe bis 35 Cent
        const float dt = static_cast<float> (n) / sr;
        vibOnset = std::min (1.f, vibOnset + dt / 0.45f);
        if (++wanderCount >= 64) { wanderCount = 0; wanderTarget = rng.bi(); }
        wander += (wanderTarget - wander) * 0.02f;
        const float vibRate = 5.2f + 0.6f * wander;
        vibPhase += vibRate * dt;
        vibPhase -= std::floor (vibPhase);
        const float vibCents = 35.f * vib * vibOnset * vibOnset * sine (vibPhase);
        const float f0 = std::max (1.f, freqHz) * std::exp2 (vibCents / 1200.f);

        float fm[3];
        formants (p.airVowel, fm);
        const float sawGain = 0.33f * (1.f - 0.75f * breath);
        const float breathGain = 2.2f * breath + 0.12f;
        const float breathCoef = std::exp (-dsp::twoPi * 6000.f / sr);

        float* outs[2] = { l, r };
        for (size_t s = 0; s < 2; ++s)
        {
            auto& sd = side[s];
            float inc[3];
            int lev[3];
            for (size_t k = 0; k < 3; ++k)
            {
                const float f = f0 * std::exp2 (detune[s][k] / 1200.f);
                inc[k] = f / sr;
                lev[k] = bank->levelFor (f);
            }
            for (size_t k = 0; k < 3; ++k)
                sd.bp[k].set (fm[k] * (s == 0 ? 1.f : 1.03f), formantQ[k], sr);

            float* out = outs[s];
            for (int i = 0; i < n; ++i)
            {
                float src = 0.f;
                for (size_t k = 0; k < 3; ++k)
                {
                    src += bank->read (dsp::WaveBank::Saw, lev[k], sd.phase[k]);
                    sd.phase[k] += inc[k];
                    if (sd.phase[k] >= 1.f) sd.phase[k] -= 1.f;
                }
                sd.breathLp = sd.noise.bi() * (1.f - breathCoef) + sd.breathLp * breathCoef;
                const float x = src * sawGain + sd.breathLp * breathGain;
                float y = 0.f;
                for (size_t k = 0; k < 3; ++k) y += formantGain[k] * sd.bp[k].run (x);
                out[i] = y * 1.6f;
            }
        }
        // Stimmen teilweise über Kreuz mischen: breit, aber monotauglich (wie bei BELL und PLUCK)
        for (int i = 0; i < n; ++i)
        {
            const float a = l[i], b = r[i];
            l[i] = 0.72f * a + 0.28f * b;
            r[i] = 0.28f * a + 0.72f * b;
        }
    }
}
