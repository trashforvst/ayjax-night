#include "GrainEngine.h"

#include <algorithm>
#include <cmath>
#include "dsp/Oscillators.h"

namespace ayx
{
    float GrainEngine::pitchRatio (float spread, float u, float u2) noexcept
    {
        const float s = dsp::clamp01 (spread);
        // Anteil der Körner, die nicht auf dem Grundton liegen: wächst mit SPREAD (höchstens 75 %),
        // damit die Tonhöhe immer erkennbar bleibt
        const float pInt = std::min (0.75f, s * 2.2f);
        if (u >= pInt) return std::exp2 ((u2 - 0.5f) * 8.f * s / 1200.f);                     // auf dem Ton, winzig verstimmt
        const float v = u / std::max (pInt, 1.0e-6f);                                            // 0..1
        if (s < 0.34f)                                  // Oktaven
            return (s > 0.15f && v > 0.8f) ? 0.5f : 2.f;
        if (s < 0.67f)                                  // Oktaven und Quinten
        {
            constexpr float set[] = { 2.f, 1.5f, 3.f, 0.5f, 4.f };
            return set[std::min (4, static_cast<int> (v * 5.f))];
        }
        // schimmernde Mikrotöne zwischen den Stufen
        constexpr float set[] = { 2.f, 1.5f, 3.f, 4.f, 0.5f, 6.f };
        const float base = set[std::min (5, static_cast<int> (v * 6.f))];
        return base * std::exp2 ((u2 - 0.5f) * 70.f * (s - 0.67f) / 0.33f / 1200.f);
    }

    void GrainEngine::prepare (float sampleRate)
    {
        sr = sampleRate;
        (void) dsp::SineTable::get();
        reset();
    }

    void GrainEngine::reset()
    {
        for (auto& g : grains) g.on = false;
        untilNext = 0.f;
    }

    void GrainEngine::start (float, float velocity, const EngineParams& p, bool legato)
    {
        vel = dsp::clamp01 (velocity);
        if (legato) return;
        for (auto& g : grains) g.on = false;
        spawn (p, true);                 // das erste Korn sofort und auf dem Grundton: klarer Einsatz
        untilNext = 0.f;
    }

    void GrainEngine::spawn (const EngineParams& p, bool first) noexcept
    {
        Grain* g = nullptr;
        for (auto& c : grains) if (! c.on) { g = &c; break; }
        if (g == nullptr) return;
        const float size = dsp::clamp01 (p.grainSize), spread = dsp::clamp01 (p.grainSpread);
        const float density = dsp::clamp01 (p.grainDensity);
        const float lenS = dsp::logMap (size, 0.015f, 0.9f) * (first ? 1.6f : rng.range (0.6f, 1.4f));
        const float rate = dsp::logMap (density, 3.f, 60.f);
        // überlappende Körner leiser, damit die Lautstärke mit DENSITY und SIZE ungefähr gleich bleibt
        const float overlap = std::max (1.f, rate * dsp::logMap (size, 0.015f, 0.9f) * 0.5f);
        g->on = true;
        g->ratio = first ? 1.f : pitchRatio (spread, rng.uni(), rng.uni());
        g->phase = rng.uni();
        g->mod = 0.f;
        g->pos = 0.f;
        g->posInc = 1.f / (lenS * sr);
        g->amp = (first ? 1.f : rng.range (0.45f, 1.f)) / std::sqrt (overlap) * (g->ratio > 1.9f ? 0.7f : 1.f);
        g->fm = 0.15f + 0.6f * (1.f - size) * rng.uni() + 0.3f * p.velBright;      // kurze Körner etwas gläserner
        const float pan = first ? 0.f : rng.bi() * (0.35f + 0.6f * spread);
        g->gl = std::sqrt (0.5f * (1.f - pan));
        g->gr = std::sqrt (0.5f * (1.f + pan));
    }

    void GrainEngine::render (float* l, float* r, int n, float freqHz, const EngineParams& p) noexcept
    {
        const auto& sine = dsp::SineTable::get();
        std::fill (l, l + n, 0.f);
        std::fill (r, r + n, 0.f);

        const float rate = dsp::logMap (dsp::clamp01 (p.grainDensity), 3.f, 60.f);
        const float limit = 0.45f * sr;
        // neue Körner in diesem Abschnitt (zufällige Abstände, im Mittel 1/rate)
        float t = untilNext;
        while (t < static_cast<float> (n))
        {
            spawn (p, false);
            t += sr / rate * rng.range (0.3f, 1.7f);
        }
        untilNext = t - static_cast<float> (n);

        for (auto& g : grains)
        {
            if (! g.on) continue;
            // tiefe Oktave nur, wo sie nicht in den Bass rutscht (der gehört der 808); zu hohe Körner fallen weg
            if (g.ratio < 1.f && freqHz * g.ratio < 70.f) g.ratio = 1.f;
            const float f = freqHz * g.ratio;
            if (f * 2.f > limit) { g.on = false; continue; }
            const float inc = f / sr;
            const float fmAmt = g.fm * std::clamp ((limit - 9.f * f) / (2.f * f), 0.f, 1.f);    // Glas-Obertöne nur, wo sie unter die Grenze passen (weich ausgeblendet)
            float phase = g.phase, mod = g.mod, pos = g.pos;
            const float pinc = g.posInc, amp = g.amp, gL = g.gl, gR = g.gr;
            for (int i = 0; i < n; ++i)
            {
                // Fenster: (4u(1-u))^2 - glatt wie sin^2, aber ohne Tabelle
                const float u4 = 4.f * pos * (1.f - pos);
                const float env = u4 * u4 * amp;
                float ph = phase;
                if (fmAmt > 0.f) { ph += sine (mod) * fmAmt * 0.16f; mod += inc * 2.f; if (mod >= 1.f) mod -= 1.f; }
                const float s = sine (ph) * env;
                phase += inc; if (phase >= 1.f) phase -= 1.f;
                l[i] += s * gL;
                r[i] += s * gR;
                pos += pinc;
                if (pos >= 1.f) { g.on = false; break; }
            }
            g.phase = phase; g.mod = mod; g.pos = pos;
        }
        for (int i = 0; i < n; ++i) { l[i] *= 0.6f; r[i] *= 0.6f; }
    }
}
