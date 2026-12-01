#pragma once

#include <array>
#include "DspUtil.h"

// Mehrstufiger Filter auf Basis des TPT-State-Variable-Filters (Zavalishin/Simper).
// Er bleibt auch bei schneller Modulation stabil; die Grenzfrequenz wird logarithmisch geglättet
// und die Koeffizienten werden alle 8 Proben neu berechnet - kein Zippern.
//
// Tiefpass/Hochpass: 1..8 Stufen = 12..96 dB/Oktave (Butterworth-Güte pro Stufe, Resonanz auf der letzten Stufe).
// Bandpass, Shelf und Glocke: eine Stufe.
namespace ayx::dsp
{
    enum class FilterType { LowPass, HighPass, BandPass, LowShelf, HighShelf, Peak };

    class Filter
    {
    public:
        static constexpr int maxStages = 8;

        void prepare (float sampleRate) noexcept
        {
            sr = sampleRate;
            nyquistLimit = sr * 0.45f;
            reset();
        }

        void setType (FilterType t) noexcept           { type = t; dirty = true; }
        void setSlope (int dbPerOctave) noexcept
        {
            const int s = std::clamp (dbPerOctave / 12, 1, maxStages);
            if (s != stages) { stages = s; dirty = true; }
        }
        // Güte und Verstärkung gleiten ebenfalls (Zeit in Sekunden), sonst springen die Koeffizienten
        void setResonance (float q, float smoothSeconds = 0.02f) noexcept
        {
            if (std::abs (q - resoTarget) < 1.0e-5f) return;
            resoTarget = q;
            resoStep = (resoTarget - reso) / std::max (1.f, smoothSeconds * sr);
        }
        void setGainDb (float db, float smoothSeconds = 0.02f) noexcept
        {
            if (std::abs (db - gainTarget) < 1.0e-4f) return;
            gainTarget = db;
            gainStep = (gainTarget - gainDb) / std::max (1.f, smoothSeconds * sr);
        }

        // Grenzfrequenz mit Glättung (Zeit in Sekunden für ~den ganzen Weg, logarithmisch)
        void setCutoff (float hz, float smoothSeconds = 0.02f) noexcept
        {
            targetLog = std::log2 (std::clamp (hz, 5.f, nyquistLimit));
            const float samples = std::max (1.f, smoothSeconds * sr);
            logStep = (targetLog - curLog) / samples;
            if (std::abs (targetLog - curLog) < 1.0e-6f) logStep = 0.f;
        }

        void snapCutoff (float hz) noexcept
        {
            curLog = targetLog = std::log2 (std::clamp (hz, 5.f, nyquistLimit));
            logStep = 0.f;
            dirty = true;
        }

        void reset() noexcept
        {
            for (auto& s : st) s = {};
            curLog = targetLog;
            logStep = 0.f;
            reso = resoTarget; resoStep = 0.f;
            gainDb = gainTarget; gainStep = 0.f;
            dirty = true;
        }

        float getCutoff() const noexcept { return std::exp2 (curLog); }

        // Stereo, in place
        void process (float* l, float* r, int n) noexcept
        {
            for (int i = 0; i < n; ++i)
            {
                tick();
                float xl = l[i], xr = r != nullptr ? r[i] : 0.f;
                for (int s = 0; s < activeStages(); ++s)
                {
                    xl = st[static_cast<size_t> (s)].l.run (xl, c[static_cast<size_t> (s)]);
                    if (r != nullptr) xr = st[static_cast<size_t> (s)].r.run (xr, c[static_cast<size_t> (s)]);
                }
                l[i] = xl;
                if (r != nullptr) r[i] = xr;
            }
        }

        // eine Probe, ein Kanal (ch 0/1) - tick() muss pro Probe einmal vorher aufgerufen werden
        void tick() noexcept
        {
            if (std::abs (resoStep) > 0.f || std::abs (gainStep) > 0.f)
            {
                reso += resoStep; gainDb += gainStep;
                if ((resoStep > 0.f && reso >= resoTarget) || (resoStep < 0.f && reso <= resoTarget)) { reso = resoTarget; resoStep = 0.f; }
                if ((gainStep > 0.f && gainDb >= gainTarget) || (gainStep < 0.f && gainDb <= gainTarget)) { gainDb = gainTarget; gainStep = 0.f; }
                if (++tickCount >= 8 || (std::abs (resoStep) <= 0.f && std::abs (gainStep) <= 0.f)) { tickCount = 0; dirty = true; }
            }
            if (std::abs (logStep) > 0.f)
            {
                curLog += logStep;
                if ((logStep > 0.f && curLog >= targetLog) || (logStep < 0.f && curLog <= targetLog)) { curLog = targetLog; logStep = 0.f; }
                if (++tickCount >= 8) { tickCount = 0; dirty = true; }
                if (std::abs (logStep) <= 0.f) dirty = true;
            }
            if (dirty) { computeCoeffs(); dirty = false; }
        }

        float processSample (int ch, float x) noexcept
        {
            for (int s = 0; s < activeStages(); ++s)
                x = (ch == 0 ? st[static_cast<size_t> (s)].l : st[static_cast<size_t> (s)].r).run (x, c[static_cast<size_t> (s)]);
            return x;
        }

    private:
        struct Coeffs { float a1 = 1.f, a2 = 0.f, a3 = 0.f, m0 = 0.f, m1 = 0.f, m2 = 1.f; };

        struct State
        {
            float ic1 = 0.f, ic2 = 0.f;
            float run (float v0, const Coeffs& k) noexcept
            {
                const float v3 = v0 - ic2;
                const float v1 = k.a1 * ic1 + k.a2 * v3;
                const float v2 = ic2 + k.a2 * ic1 + k.a3 * v3;
                ic1 = 2.f * v1 - ic1;
                ic2 = 2.f * v2 - ic2;
                return k.m0 * v0 + k.m1 * v1 + k.m2 * v2;
            }
        };

        struct StereoState { State l, r; };

        int activeStages() const noexcept
        {
            return (type == FilterType::LowPass || type == FilterType::HighPass) ? stages : 1;
        }

        void computeCoeffs() noexcept
        {
            const float fc = std::exp2 (curLog);
            const float wg = std::tan (pi * std::min (fc, nyquistLimit) / sr);
            const int n = activeStages();

            for (int s = 0; s < n; ++s)
            {
                auto& k = c[static_cast<size_t> (s)];
                float q = 0.70710678f;

                if (type == FilterType::LowPass || type == FilterType::HighPass)
                {
                    // Butterworth-Güte der Stufe s in einer Kaskade der Ordnung 2n; die Stufe mit der höchsten Güte trägt die Resonanz
                    const float order = 2.f * static_cast<float> (n);
                    const float ang = pi * (2.f * static_cast<float> (s + 1) - 1.f) / (2.f * order);
                    q = 1.f / (2.f * std::cos (ang));
                    if (s == n - 1) q *= std::max (0.5f, reso);     // die letzte Stufe hat die höchste Güte
                }
                else
                    q = std::max (0.1f, reso);

                float g = wg, kk = 1.f / q, a = 1.f;

                switch (type)
                {
                    case FilterType::LowPass:   k.m0 = 0.f; k.m1 = 0.f; k.m2 = 1.f; break;
                    case FilterType::HighPass:  k.m0 = 1.f; k.m1 = -kk; k.m2 = -1.f; break;
                    case FilterType::BandPass:  k.m0 = 0.f; k.m1 = kk;  k.m2 = 0.f; break;    // Spitze = 1
                    case FilterType::Peak:
                        a = std::pow (10.f, gainDb / 40.f);
                        kk = 1.f / (q * a);
                        k.m0 = 1.f; k.m1 = kk * (a * a - 1.f); k.m2 = 0.f;
                        break;
                    case FilterType::LowShelf:
                        a = std::pow (10.f, gainDb / 40.f);
                        g = wg / std::sqrt (a);
                        k.m0 = 1.f; k.m1 = kk * (a - 1.f); k.m2 = a * a - 1.f;
                        break;
                    case FilterType::HighShelf:
                        a = std::pow (10.f, gainDb / 40.f);
                        g = wg * std::sqrt (a);
                        k.m0 = a * a; k.m1 = kk * (1.f - a) * a; k.m2 = 1.f - a * a;
                        break;
                }

                k.a1 = 1.f / (1.f + g * (g + kk));
                k.a2 = g * k.a1;
                k.a3 = g * k.a2;
            }
        }

        FilterType type = FilterType::LowPass;
        int stages = 1, tickCount = 0;
        float sr = 48000.f, nyquistLimit = 21600.f;
        float reso = 0.70710678f, resoTarget = 0.70710678f, resoStep = 0.f, gainDb = 0.f, gainTarget = 0.f, gainStep = 0.f;
        float curLog = 14.f, targetLog = 14.f, logStep = 0.f;
        bool dirty = true;
        std::array<Coeffs, maxStages> c {};
        std::array<StereoState, maxStages> st {};
    };
}
