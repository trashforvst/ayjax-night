#include "PadEngine.h"

#include <algorithm>
#include <cmath>

namespace ayx
{
    void PadEngine::prepare (float sampleRate)
    {
        sr = sampleRate;
        bank = dsp::WaveBank::get (sampleRate);
        (void) dsp::SineTable::get();
        reset();
    }

    void PadEngine::reset()
    {
        phase.fill (0.f);
        noiseLp = 0.f;
    }

    void PadEngine::start (float, float, const EngineParams&, bool legato)
    {
        if (! legato)
            for (auto& ph : phase) ph = rng.uni();       // zufällige Phasen: breiter, lebendiger Einsatz
    }

    void PadEngine::render (float* l, float* r, int n, float freqHz, const EngineParams& p) noexcept
    {
        const auto& sine = dsp::SineTable::get();
        const int voices = unisonCount (p.padUnison);
        const float spreadCents = 30.f * p.padUnison;
        const float width = std::min (1.f, p.padUnison * 1.6f);
        const float m = dsp::clamp01 (p.padMorph);
        // Gewichte Sinus / Säge / Rechteck
        const float wSine = m < 0.5f ? 1.f - 2.f * m : 0.f;
        const float wSaw  = m < 0.5f ? 2.f * m : 2.f - 2.f * m;
        const float wPul  = m < 0.5f ? 0.f : 2.f * m - 1.f;
        const float norm = 0.5f / std::sqrt (static_cast<float> (voices));

        float inc[maxUnison] {}, gl[maxUnison] {}, gr[maxUnison] {};
        int lev[maxUnison] {};
        for (int v = 0; v < voices; ++v)
        {
            const float pos = voices == 1 ? 0.f : static_cast<float> (v) / static_cast<float> (voices - 1) * 2.f - 1.f;    // -1..1
            const float f = std::max (1.f, freqHz) * std::exp2 (spreadCents * pos / 1200.f);
            inc[v] = f / sr;
            lev[v] = bank->levelFor (f);
            // Stereo: abwechselnd links/rechts, außen am breitesten
            const float pan = std::clamp (pos * width * ((v & 1) ? -1.f : 1.f), -1.f, 1.f);
            gl[v] = norm * std::min (1.f, 1.f - pan);
            gr[v] = norm * std::min (1.f, 1.f + pan);
        }
        // Sinus wird über der Nyquist-Grenze ausgeblendet (sehr hohe Noten)
        const float sineOk = std::clamp ((0.45f * sr - freqHz) / (0.05f * sr), 0.f, 1.f);
        const float noiseCoef = std::exp (-dsp::twoPi * 3000.f / sr);

        for (int i = 0; i < n; ++i)
        {
            float a = 0.f, b = 0.f;
            for (int v = 0; v < voices; ++v)
            {
                float& ph = phase[static_cast<size_t> (v)];
                float s = 0.f;
                if (wSine > 0.f) s += wSine * sineOk * sine (ph);
                if (wSaw > 0.f)  s += wSaw * bank->read (dsp::WaveBank::Saw, lev[v], ph);
                if (wPul > 0.f)  s += wPul * bank->read (dsp::WaveBank::Pulse, lev[v], ph);
                ph += inc[v];
                if (ph >= 1.f) ph -= 1.f;
                a += s * gl[v];
                b += s * gr[v];
            }
            // leises Rauschen (Luft), etwas gefiltert
            noiseLp = noise.bi() * (1.f - noiseCoef) + noiseLp * noiseCoef;
            const float nz = noiseLp * 0.05f;
            l[i] = a + nz;
            r[i] = b + nz;
        }
    }
}
