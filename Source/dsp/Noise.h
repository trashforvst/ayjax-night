#pragma once

#include <array>
#include "DspUtil.h"
#include "Filter.h"

// Rausch-Generatoren: weiß, rosa (Paul-Kellet-Filter) und "Murmeln" (Stimmengewirr hinter einer Wand),
// das komplett selbst erzeugt wird: rosa Rauschen durch drei Formant-Bandpässe, jeweils mit eigener
// Silben-Hüllkurve (3..7 Hz, zufällig) - klingt wie viele Stimmen, ohne ein einziges Sample.
namespace ayx::dsp
{
    class NoiseGen
    {
    public:
        explicit NoiseGen (std::uint32_t seed = 1234u) : rng (seed) {}

        void reseed (std::uint32_t seed) noexcept { rng = Rng (seed); reset(); }
        void reset() noexcept { b0 = b1 = b2 = b3 = b4 = b5 = b6 = 0.f; }

        float white() noexcept { return rng.bi(); }

        float pink() noexcept
        {
            const float w = rng.bi();
            b0 = 0.99886f * b0 + w * 0.0555179f;
            b1 = 0.99332f * b1 + w * 0.0750759f;
            b2 = 0.96900f * b2 + w * 0.1538520f;
            b3 = 0.86650f * b3 + w * 0.3104856f;
            b4 = 0.55000f * b4 + w * 0.5329522f;
            b5 = -0.7616f * b5 - w * 0.0168980f;
            const float p = b0 + b1 + b2 + b3 + b4 + b5 + b6 + w * 0.5362f;
            b6 = w * 0.115926f;
            return p * 0.11f;
        }

    private:
        Rng rng;
        float b0 = 0.f, b1 = 0.f, b2 = 0.f, b3 = 0.f, b4 = 0.f, b5 = 0.f, b6 = 0.f;
    };

    class Murmur
    {
    public:
        void prepare (float sampleRate, std::uint32_t seed)
        {
            sr = sampleRate;
            noiseL.reseed (seed);
            noiseR.reseed (seed ^ 0xa5a5a5a5u);
            static constexpr std::array<float, voices> formant { 420.f, 1150.f, 2450.f };
            static constexpr std::array<float, voices> q { 3.5f, 4.f, 5.f };
            for (size_t v = 0; v < voices; ++v)
            {
                bp[v].prepare (sr); bp[v].setType (FilterType::BandPass); bp[v].setResonance (q[v]); bp[v].snapCutoff (formant[v]);
                syl[v].prepare (sr, 3.f + 1.7f * static_cast<float> (v), seed + static_cast<std::uint32_t> (v) * 7919u);
                wander[v].prepare (sr, 0.4f, seed + 101u + static_cast<std::uint32_t> (v));
                base[v] = formant[v];
            }
            reset();
        }

        void reset() noexcept { for (auto& f : bp) f.reset(); }

        // ein Stereo-Wert (Pegel ca. -20 dBFS)
        void next (float& outL, float& outR) noexcept
        {
            outL = outR = 0.f;
            const float pl = noiseL.pink(), pr = noiseR.pink();
            for (size_t v = 0; v < voices; ++v)
            {
                const float s = syl[v].next();
                const float gate = std::max (0.f, s * 1.4f + 0.2f);              // Silben: an/aus mit weichen Kanten
                if (++retune >= 64) { retune = 0; bp[v].setCutoff (base[v] * (1.f + 0.18f * wander[v].next()), 0.05f); }
                else wander[v].next();
                bp[v].tick();
                outL += bp[v].processSample (0, pl) * gate;
                outR += bp[v].processSample (1, pr) * gate;
            }
            outL *= 0.9f; outR *= 0.9f;
        }

    private:
        static constexpr size_t voices = 3;
        float sr = 48000.f;
        int retune = 0;
        NoiseGen noiseL, noiseR;
        std::array<Filter, voices> bp;
        std::array<SmoothRandom, voices> syl, wander;
        std::array<float, voices> base {};
    };
}
