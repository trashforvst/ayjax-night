#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <juce_core/juce_core.h>

// Kleine Helfer, die alle DSP-Bausteine benutzen. Alles ist echtzeitfest: keine Speicheranforderung, keine Sperren.
namespace ayx::dsp
{
    constexpr float pi    = juce::MathConstants<float>::pi;
    constexpr float twoPi = juce::MathConstants<float>::twoPi;

    inline float dbToGain (float db) noexcept   { return std::pow (10.f, db * 0.05f); }
    inline float gainToDb (float g) noexcept    { return 20.f * std::log10 (std::max (g, 1.0e-9f)); }
    inline float clamp01 (float x) noexcept     { return std::clamp (x, 0.f, 1.f); }
    inline float lerp (float a, float b, float t) noexcept { return a + (b - a) * t; }

    // logarithmische Abbildung 0..1 -> lo..hi (für Frequenzen und Zeiten)
    inline float logMap (float u, float lo, float hi) noexcept { return lo * std::pow (hi / lo, clamp01 (u)); }

    inline float smoothstep (float e0, float e1, float x) noexcept
    {
        const float t = clamp01 ((x - e0) / (e1 - e0));
        return t * t * (3.f - 2.f * t);
    }

    // Schnelles tanh (Padé 7/6, auf ±1 begrenzt). Fehler < 2e-4 im Bereich ±4, monoton.
    inline float fastTanh (float x) noexcept
    {
        x = std::clamp (x, -4.97f, 4.97f);
        const float x2 = x * x;
        const float num = x * (135135.f + x2 * (17325.f + x2 * (378.f + x2)));
        const float den = 135135.f + x2 * (62370.f + x2 * (3150.f + x2 * 28.f));
        return std::clamp (num / den, -1.f, 1.f);
    }

    // Zufallszahlen für den Audio-Thread (xorshift32, deterministisch pro Instanz)
    struct Rng
    {
        explicit Rng (std::uint32_t seed = 0x9e3779b9u) noexcept : state (seed == 0 ? 1u : seed) {}

        std::uint32_t nextU32() noexcept
        {
            state ^= state << 13; state ^= state >> 17; state ^= state << 5;
            return state;
        }

        float uni() noexcept      { return static_cast<float> (nextU32() >> 8) * (1.f / 16777216.f); }   // 0..1
        float bi() noexcept       { return uni() * 2.f - 1.f; }                                          // -1..1
        float range (float lo, float hi) noexcept { return lo + (hi - lo) * uni(); }

        std::uint32_t state;
    };

    // Einpoliger Tiefpass (für Glättung, Dämpfung im Hall, Hüllkurven)
    struct OnePole
    {
        void setCutoff (float hz, float sampleRate) noexcept
        {
            const float x = std::exp (-twoPi * std::clamp (hz, 1.f, sampleRate * 0.49f) / sampleRate);
            b = 1.f - x;
        }
        void setCoeff (float coeff) noexcept { b = coeff; }
        float process (float in) noexcept    { z += b * (in - z); return z; }
        void reset (float v = 0.f) noexcept  { z = v; }

        float b = 1.f, z = 0.f;
    };

    // DC-Sperre (Hochpass ~10 Hz)
    struct DcBlocker
    {
        void prepare (float sampleRate) noexcept { r = 1.f - (twoPi * 10.f / sampleRate); }
        float process (float in) noexcept
        {
            const float out = in - x1 + r * y1;
            x1 = in; y1 = out;
            return out;
        }
        void reset() noexcept { x1 = y1 = 0.f; }

        float r = 0.999f, x1 = 0.f, y1 = 0.f;
    };

    // Glatter Zufallsverlauf (für organische Bewegung): neuer Zielwert alle 1/rate Sekunden, weich angefahren
    struct SmoothRandom
    {
        void prepare (float sampleRate, float rateHz, std::uint32_t seed) noexcept
        {
            sr = sampleRate; rng = Rng (seed); setRate (rateHz);
            from = to = rng.bi(); phase = 0.f;
        }
        void setRate (float rateHz) noexcept { inc = std::max (0.01f, rateHz) / sr; }
        float next() noexcept
        {
            phase += inc;
            if (phase >= 1.f) { phase -= 1.f; from = to; to = rng.bi(); }
            const float t = phase * phase * (3.f - 2.f * phase);
            return from + (to - from) * t;
        }

        float sr = 48000.f, inc = 0.f, phase = 0.f, from = 0.f, to = 0.f;
        Rng rng;
    };

    // Werte, die nur einmal pro Steuer-Abschnitt gesetzt werden, Probe für Probe linear interpolieren
    struct Interp
    {
        void reset (float v) noexcept { cur = target = v; step = 0.f; left = 0; }
        void set (float v, int samples) noexcept
        {
            if (left == 0 && std::abs (v - cur) < 1.0e-9f) { target = cur; return; }     // schon da: nicht als "in Bewegung" zählen
            target = v;
            left = std::max (1, samples);
            step = (target - cur) / static_cast<float> (left);
        }
        float next() noexcept
        {
            if (left > 0) { cur += step; if (--left == 0) cur = target; }
            return cur;
        }
        bool moving() const noexcept { return left > 0; }

        float cur = 0.f, target = 0.f, step = 0.f;
        int left = 0;
    };
}
