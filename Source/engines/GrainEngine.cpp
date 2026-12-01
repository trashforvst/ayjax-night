#include "GrainEngine.h"

#include <algorithm>
#include <cmath>
#include "dsp/Oscillators.h"

namespace ayx
{
    float GrainEngine::pitchRatio (float spread, float u, float u2) noexcept
    {
        const float s = dsp::clamp01 (spread);
        // Grundton bleibt immer am häufigsten, damit die Tonhöhe erkennbar ist
        if (u < 0.45f - 0.2f * s) return std::exp2 ((u2 - 0.5f) * 8.f * s / 1200.f);          // winzige Verstimmung
        const float v = (u - (0.45f - 0.2f * s)) / (0.55f + 0.2f * s);                          // 0..1
        if (s < 0.34f)                                  // Oktaven
            return v < 0.5f ? 2.f : (s > 0.15f && v > 0.85f ? 0.5f : 1.f);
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
            const float f = freqHz * g.ratio;
            if (f * 2.f > limit) { g.on = false; continue; }      // Korn (mit Obertönen) wäre über der Grenze
            const float inc = f / sr;
            const float fmAmt = g.fm * std::clamp ((limit - 9.f * f) / (2.f * f), 0.f, 1.f);    // Glas-Obertöne nur, wo sie unter die Grenze passen (weich ausgeblendet)
            for (int i = 0; i < n; ++i)
            {
                // Fenster: sin^2 (weich ein und aus)
                const float w = sine (g.pos * 0.5f);
                const float env = w * w * g.amp;
                const float m = sine (g.mod) * fmAmt;
                const float s = sine (g.phase + m * 0.16f) * env;
                g.phase += inc; if (g.phase >= 1.f) g.phase -= 1.f;
                g.mod += inc * 2.f; if (g.mod >= 1.f) g.mod -= 1.f;
                l[i] += s * g.gl;
                r[i] += s * g.gr;
                g.pos += g.posInc;
                if (g.pos >= 1.f) { g.on = false; break; }
            }
        }
        for (int i = 0; i < n; ++i) { l[i] *= 0.6f; r[i] *= 0.6f; }
    }
}
