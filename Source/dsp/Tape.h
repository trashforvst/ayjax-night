#pragma once

#include <memory>
#include <juce_dsp/juce_dsp.h>
#include "DspUtil.h"
#include "Noise.h"
#include "Envelope.h"
#include "Oscillators.h"

// Tape-Stufe (GRIT): Sättigung (asymmetrisch, warm) und Bitreduktion laufen mit 4x Oversampling
// (polyphase IIR-Halbband, wenig Latenz) - so entstehen keine hörbaren Spiegelfrequenzen.
// Danach Höhenverlust (zwei einpolige Tiefpässe) und Bandrauschen, das dem Signal folgt:
// ohne Ton kein Rauschen (Stille bleibt Stille).
namespace ayx::dsp
{
    class TapeStage
    {
    public:
        struct Params
        {
            float drive = 0.f;     // 0..1
            float crush = 0.f;     // 0..1
            float hiss = 0.f;      // 0..1
            float tone = 0.f;      // 0..1 (mehr = dunkler)
        };

        void prepare (float sampleRate, int maxBlock)
        {
            sr = sampleRate;
            os = std::make_unique<juce::dsp::Oversampling<float>> (2, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, false, false);
            os->initProcessing (static_cast<size_t> (maxBlock));
            dcL.prepare (sr); dcR.prepare (sr);
            follow.prepare (sr, 5.f, 400.f);
            reset();
        }

        void reset() noexcept
        {
            if (os != nullptr) os->reset();
            dcL.reset(); dcR.reset();
            for (auto* f : { &lp1L, &lp2L, &lp1R, &lp2R }) f->reset();
            follow.reset();
            noise.reset();
            driveI.reset (cur.drive); crushI.reset (cur.crush);
        }

        float latency() const noexcept { return os != nullptr ? os->getLatencyInSamples() : 0.f; }

        void setParams (const Params& p, int rampSamples) noexcept
        {
            cur = p;
            driveI.set (p.drive, rampSamples * 4);
            crushI.set (p.crush, rampSamples * 4);
            const float fc = 20000.f * std::pow (0.11f, clamp01 (p.tone));
            for (auto* f : { &lp1L, &lp2L, &lp1R, &lp2R }) f->setCutoff (std::min (fc, sr * 0.45f), sr);
            hissGain = p.hiss <= 0.0005f ? 0.f : dbToGain (-66.f + 34.f * p.hiss);
        }

        void process (float* l, float* r, int n) noexcept
        {
            // Hüllkurve des Eingangs für das Rauschen
            for (int i = 0; i < n; ++i) env[static_cast<size_t> (i)] = follow.process (std::max (std::abs (l[i]), std::abs (r[i])));

            float* chans[2] = { l, r };
            juce::dsp::AudioBlock<float> block (chans, 2, static_cast<size_t> (n));
            auto up = os->processSamplesUp (block);
            float* ul = up.getChannelPointer (0);
            float* ur = up.getChannelPointer (1);
            const int un = static_cast<int> (up.getNumSamples());

            // Kennlinie: Konstanten einmal pro Abschnitt (Drive/Crush gleiten von Abschnitt zu Abschnitt)
            for (int i = 0; i < un; ++i) { driveI.next(); crushI.next(); }
            const Shape sh (driveI.cur, crushI.cur);
            for (int i = 0; i < un; ++i)
            {
                ul[i] = sh (ul[i]);
                ur[i] = sh (ur[i]);
            }
            os->processSamplesDown (block);

            for (int i = 0; i < n; ++i)
            {
                float a = dcL.process (l[i]), b = dcR.process (r[i]);
                a = lp2L.process (lp1L.process (a));
                b = lp2R.process (lp1R.process (b));
                if (hissGain > 0.f)
                {
                    const float gate = std::min (1.f, env[static_cast<size_t> (i)] * 8.f);
                    a += noise.pink() * hissGain * gate;
                    b += noise.pink() * hissGain * gate;
                }
                l[i] = a; r[i] = b;
            }
        }

        // Kennlinie mit vorberechneten Konstanten (öffentlich für den Aliasing-Test gegen eine hoch überabgetastete Referenz)
        struct Shape
        {
            Shape (float driveIn, float crushIn) noexcept : drive (driveIn), crush (crushIn)
            {
                if (drive > 0.0005f)
                {
                    // Bezugspegel 0.25: dort bleibt die Lautstärke gleich; leise Anteile werden etwas angehoben (Band-Kompression)
                    g = dbToGain (20.f * drive);
                    bias = 0.18f * drive;
                    tb = fastTanh (bias);
                    norm = 0.25f / std::max (1.0e-4f, fastTanh (0.25f * g + bias) - tb);
                    wet = std::min (1.f, drive * 4.f);
                }
                if (crush > 0.0005f)
                {
                    const float bits = 16.f - 11.f * std::pow (crush, 0.7f);
                    q = std::exp2 (bits - 1.f);
                    invQ = 1.f / (twoPi * q);
                    crushWet = std::min (1.f, crush * 3.f);
                }
            }

            float operator() (float x) const noexcept
            {
                if (drive > 0.0005f)
                {
                    const float y = (fastTanh (x * g + bias) - tb) * norm;
                    x = x + (y - x) * wet;
                }
                if (crush > 0.0005f)
                {
                    // weiche Treppe statt harter Stufen: gleiche Stufenhöhe, aber glatte Kanten -> viel weniger Spiegelfrequenzen
                    const float yq = x - SineTable::get() (q * x) * invQ;
                    x = x + (yq - x) * crushWet;
                }
                return x;
            }

            float drive, crush, g = 1.f, bias = 0.f, tb = 0.f, norm = 1.f, wet = 0.f, q = 1.f, invQ = 1.f, crushWet = 0.f;
        };

        static float shape (float x, float drive, float crush) noexcept { return Shape (drive, crush) (x); }

    private:
        float sr = 48000.f, hissGain = 0.f;
        Params cur;
        std::unique_ptr<juce::dsp::Oversampling<float>> os;
        DcBlocker dcL, dcR;
        OnePole lp1L, lp2L, lp1R, lp2R;
        EnvelopeFollower follow;
        NoiseGen noise { 0x51f2a7u };
        Interp driveI, crushI;
        std::array<float, 64> env {};      // pro Steuer-Abschnitt (max. 64 Proben)
    };

    // Ausgangsbegrenzer: weicher Begrenzer (Spitze) + sanfte Kennlinie, damit nichts übersteuert.
    class SoftLimiter
    {
    public:
        void prepare (float sampleRate) noexcept
        {
            att = 1.f - std::exp (-1.f / (0.0008f * sampleRate));
            rel = 1.f - std::exp (-1.f / (0.15f * sampleRate));
            g = 1.f;
        }
        void reset() noexcept { g = 1.f; }

        void process (float* l, float* r, int n) noexcept
        {
            constexpr float thr = 0.84f;           // ca. -1.5 dBFS
            for (int i = 0; i < n; ++i)
            {
                const float pk = std::max (std::abs (l[i]), std::abs (r[i]));
                const float target = pk > thr ? thr / pk : 1.f;
                g += (target < g ? att : rel) * (target - g);
                l[i] = clip (l[i] * g);
                r[i] = clip (r[i] * g);
            }
        }

        float gainReduction() const noexcept { return g; }

    private:
        static float clip (float x) noexcept
        {
            const float a = std::abs (x);
            if (a <= 0.85f) return x;
            // nie über 0.94 (-0.5 dBFS): Reserve für Zwischenwerte (True Peak) nach dem Wandeln
            return std::copysign (0.85f + 0.09f * fastTanh ((a - 0.85f) / 0.09f), x);
        }

        float att = 0.1f, rel = 0.001f, g = 1.f;
    };
}
