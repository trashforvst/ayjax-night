#pragma once

#include "DspUtil.h"

// Hüllkurven-Folger (Spitze oder Effektivwert) und Transienten-Erkennung (schnelle gegen langsame Hüllkurve).
namespace ayx::dsp
{
    class EnvelopeFollower
    {
    public:
        void prepare (float sampleRate, float attackMs, float releaseMs) noexcept
        {
            sr = sampleRate;
            setTimes (attackMs, releaseMs);
            reset();
        }

        void setTimes (float attackMs, float releaseMs) noexcept
        {
            att = 1.f - std::exp (-1.f / (std::max (0.05f, attackMs) * 0.001f * sr));
            rel = 1.f - std::exp (-1.f / (std::max (0.05f, releaseMs) * 0.001f * sr));
        }

        float process (float x) noexcept
        {
            const float a = std::abs (x);
            env += (a > env ? att : rel) * (a - env);
            return env;
        }

        float value() const noexcept { return env; }
        void reset() noexcept { env = 0.f; }

    private:
        float sr = 48000.f, att = 0.1f, rel = 0.001f, env = 0.f;
    };

    // liefert 0..1: wie stark gerade ein Anschlag (Transient) ist
    class TransientDetector
    {
    public:
        void prepare (float sampleRate) noexcept
        {
            fast.prepare (sampleRate, 0.3f, 12.f);
            slow.prepare (sampleRate, 25.f, 120.f);
        }

        float process (float x) noexcept
        {
            const float f = fast.process (x), s = slow.process (x);
            if (f < 1.0e-5f) return 0.f;
            return clamp01 ((f / (s + 1.0e-6f) - 1.15f) * 0.9f);
        }

        void reset() noexcept { fast.reset(); slow.reset(); }

    private:
        EnvelopeFollower fast, slow;
    };
}
