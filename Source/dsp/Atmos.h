#pragma once

#include <array>
#include <cmath>
#include "DspUtil.h"

// ATMOS - eine Geräusch-Ebene unter dem Klang (wie eine Feldaufnahme im Loop), ganz ohne Aufnahmen berechnet:
//   VINYL  Knistern und Knacken einer Platte, leises Rauschen, Rumpeln
//   RAIN   viele kleine Tropfen auf einem leisen Regenteppich
//   WIND   wanderndes, böiges Rauschen (links und rechts verschieden)
//   TAPE   Bandrauschen mit leichtem Flattern
//   STATIC Funk-/Radio-Rauschen mit Aussetzern
// Die Ebene folgt dem Spiel: sie blendet mit der ersten Note ein und nach dem Loslassen der letzten Taste in etwa 7 s aus,
// damit nichts rauscht, wenn das Instrument schweigt. Alles läuft im Audio-Thread ohne Speicheranforderung.
namespace ayx::dsp
{
    class Atmos
    {
    public:
        enum Type { Off = 0, Vinyl, Rain, Wind, Tape, Static, NumTypes };

        void prepare (float sampleRate) noexcept
        {
            sr = sampleRate;
            reset();
        }

        void reset() noexcept
        {
            gate = 0.f; hpL = hpR = lpL = lpR = 0.f; lp2L = lp2R = 0.f; rumble = 0.f;
            for (auto& d : drops) d.amp = 0.f;
            windF[0] = windF[1] = 500.f; windG[0] = windG[1] = 0.5f;
            for (auto& s : windSvf) s = {};
            gustPhase = 0.f; flutter = 0.f; staticHold = 0.f; staticCount = 0; staticGate = 1.f; staticGateT = 1.f;
            clickL = clickR = 0.f;
        }

        bool audible() const noexcept { return gate > 0.f; }

        // Addiert die Ebene auf l/r. active = gerade klingt etwas (Stimmen aktiv).
        void process (float* l, float* r, int n, int type, float level, bool active) noexcept
        {
            const float target = (active && type != Off && level > 0.f) ? 1.f : 0.f;
            const float coef = 1.f - std::exp (-static_cast<float> (n) / ((target > gate ? 0.35f : 1.0f) * sr));
            const float g0 = gate;
            gate += (target - gate) * coef;
            if (gate < 1.0e-3f && target < 0.5f) { gate = 0.f; return; }
            if (type <= Off || type >= NumTypes) return;
            const float lv = level * level * 0.5f;
            const float step = (gate - g0) / static_cast<float> (n);
            float g = g0;
            for (int i = 0; i < n; ++i)
            {
                float a = 0.f, b = 0.f;
                switch (type)
                {
                    case Vinyl:  vinyl (a, b); break;
                    case Rain:   rain (a, b); break;
                    case Wind:   wind (a, b, i == 0); break;
                    case Tape:   tape (a, b); break;
                    case Static: radio (a, b); break;
                    default: break;
                }
                g += step;
                l[i] += a * lv * g;
                r[i] += b * lv * g;
            }
        }

    private:
        void vinyl (float& a, float& b) noexcept
        {
            // seltene Knackser (beide Seiten), häufiges feines Knistern (je Seite), Rauschen, Rumpeln
            float popL = 0.f, popR = 0.f;
            if (rng.uni() < 6.f / sr) { const float v = rng.bi() * (0.4f + 0.6f * rng.uni()); popL = v; popR = v * 0.8f; }
            if (rng.uni() < 90.f / sr) popL += rng.bi() * cube (rng.uni()) * 0.5f;
            if (rng.uni() < 90.f / sr) popR += rng.bi() * cube (rng.uni()) * 0.5f;
            clickL = clickL * 0.55f + popL;  clickR = clickR * 0.55f + popR;      // kurze Ausschwinger
            const float hiss = noise() * 0.035f;
            rumble += 0.002f * (noise() - rumble);
            a = hp (clickL, hpL) + hiss + rumble * 0.2f;
            b = hp (clickR, hpR) + hiss + rumble * 0.2f;
        }

        void rain (float& a, float& b) noexcept
        {
            if (rng.uni() < 260.f / sr)
                for (auto& d : drops)
                    if (d.amp < 1.0e-4f)
                    {
                        const float f = 1500.f + 6000.f * rng.uni();
                        const float w = twoPi * f / sr, rr = std::exp (-1.f / ((0.0015f + 0.004f * rng.uni()) * sr));
                        d.cr = rr * std::cos (w); d.ci = rr * std::sin (w);
                        d.re = 0.f; d.im = 0.f; d.amp = 0.06f + 0.4f * cube (rng.uni());
                        d.re = d.amp;
                        const float pan = rng.bi();
                        d.gl = 0.5f - 0.45f * pan; d.gr = 0.5f + 0.45f * pan;
                        break;
                    }
            float x = 0.f, y = 0.f;
            for (auto& d : drops)
            {
                if (d.amp < 1.0e-4f) continue;
                const float re = d.re * d.cr - d.im * d.ci;
                d.im = d.re * d.ci + d.im * d.cr; d.re = re;
                d.amp = std::abs (d.re) + std::abs (d.im);
                x += d.im * d.gl; y += d.im * d.gr;
            }
            // Regenteppich: gefiltertes Rauschen
            lpL += 0.25f * (noise() - lpL); lpR += 0.25f * (noise() - lpR);
            lp2L += 0.25f * (lpL - lp2L); lp2R += 0.25f * (lpR - lp2R);
            a = x + (lpL - lp2L) * 0.18f;
            b = y + (lpR - lp2R) * 0.18f;
        }

        void wind (float& a, float& b, bool update) noexcept
        {
            if (update)
            {
                gustPhase += 1.f / sr * 32.f;
                for (int c = 0; c < 2; ++c)
                {
                    // langsam wandernde Mitte und Böen
                    windF[c] += (250.f + 600.f * rng.uni() - windF[c]) * 0.004f;
                    windG[c] += (0.25f + 0.75f * rng.uni() - windG[c]) * 0.006f;
                    windSvf[static_cast<size_t> (c)].set (windF[c], 2.5f, sr);
                }
            }
            a = windSvf[0].bp (noise()) * windG[0] * 0.6f;
            b = windSvf[1].bp (noise()) * windG[1] * 0.6f;
        }

        void tape (float& a, float& b) noexcept
        {
            flutter += (rng.bi() - flutter) * 0.0005f;
            const float m = 1.f + flutter * 0.6f;
            lpL += 0.5f * (noise() - lpL); lpR += 0.5f * (noise() - lpR);
            hpL += 0.04f * (lpL - hpL); hpR += 0.04f * (lpR - hpR);
            a = (lpL - hpL) * 0.19f * m;
            b = (lpR - hpR) * 0.19f * m;
        }

        void radio (float& a, float& b) noexcept
        {
            // Abtast-Halten (rauer Klang), Bandbegrenzung, unregelmäßige Aussetzer
            if (++staticCount >= 3) { staticCount = 0; staticHold = noise(); }
            if (rng.uni() < 4.f / sr) staticGateT = rng.uni() < 0.35f ? 0.1f : 1.f;
            staticGate += (staticGateT - staticGate) * 0.002f;
            lpL += 0.3f * (staticHold - lpL);
            hpL += 0.05f * (lpL - hpL);
            const float s = (lpL - hpL) * 0.25f * staticGate;
            a = s; b = s * 0.9f + noise() * 0.004f;
        }

        struct Svf
        {
            float g = 0.f, k = 1.f, ic1 = 0.f, ic2 = 0.f, a1 = 0.f, a2 = 0.f, a3 = 0.f;
            void set (float hz, float q, float rate) noexcept
            {
                g = std::tan (pi * std::min (hz, 0.45f * rate) / rate); k = 1.f / q;
                a1 = 1.f / (1.f + g * (g + k)); a2 = g * a1; a3 = g * a2;
            }
            float bp (float v0) noexcept
            {
                const float v3 = v0 - ic2;
                const float v1 = a1 * ic1 + a2 * v3;
                const float v2 = ic2 + a2 * ic1 + a3 * v3;
                ic1 = 2.f * v1 - ic1; ic2 = 2.f * v2 - ic2;
                return v1;
            }
        };
        struct Drop { float re = 0.f, im = 0.f, cr = 0.f, ci = 0.f, amp = 0.f, gl = 0.5f, gr = 0.5f; };

        static float cube (float x) noexcept { return x * x * x; }
        float noise() noexcept { return rng.bi(); }
        static float hp (float x, float& z) noexcept { z += 0.15f * (x - z); return x - z; }

        float sr = 48000.f, gate = 0.f;
        Rng rng { 0x0badf00du };
        float hpL = 0.f, hpR = 0.f, lpL = 0.f, lpR = 0.f, lp2L = 0.f, lp2R = 0.f, rumble = 0.f, clickL = 0.f, clickR = 0.f;
        std::array<Drop, 24> drops {};
        float windF[2] { 500.f, 500.f }, windG[2] { 0.5f, 0.5f };
        std::array<Svf, 2> windSvf {};
        float gustPhase = 0.f, flutter = 0.f, staticHold = 0.f, staticGate = 1.f, staticGateT = 1.f;
        int staticCount = 0;
    };
}
