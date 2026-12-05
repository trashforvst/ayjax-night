#pragma once

#include <array>
#include <cmath>
#include <vector>
#include "DspUtil.h"
#include "Oscillators.h"

// Effekte der festen Kette (nach der Tape-Stufe): VHS-Wobble, Chorus/Ensemble, Ping-Pong-Delay,
// Shimmer (Oktave nach oben im Hall) und Reverse (rückwärts laufender Hall für Übergänge).
// Alle Puffer werden in prepare() angelegt; process() fordert keinen Speicher an und sperrt nichts.
namespace ayx::dsp
{
    // Verzögerungsleitung (Zweierpotenz), lesen mit Bruchteil (Hermite, 4 Punkte: wenig Höhenverlust bei Modulation)
    struct Line
    {
        void allocate (int minSize)
        {
            int s = 1;
            while (s < minSize) s <<= 1;
            buf.assign (static_cast<size_t> (s), 0.f);
            mask = s - 1;
            w = 0;
        }
        void clear() noexcept { std::fill (buf.begin(), buf.end(), 0.f); }
        int size() const noexcept { return mask + 1; }
        void push (float v) noexcept { w = (w + 1) & mask; buf[static_cast<size_t> (w)] = v; }
        float at (int d) const noexcept { return buf[static_cast<size_t> ((w - d) & mask)]; }

        // d = Verzögerung in Proben hinter dem zuletzt geschriebenen Wert (>= 1)
        float read (float d) const noexcept
        {
            const int i = static_cast<int> (d);
            const float t = d - static_cast<float> (i);
            const float y0 = at (i - 1), y1 = at (i), y2 = at (i + 1), y3 = at (i + 2);
            const float c1 = 0.5f * (y2 - y0);
            const float c2 = y0 - 2.5f * y1 + 2.f * y2 - 0.5f * y3;
            const float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
            return ((c3 * t + c2) * t + c1) * t + y1;
        }

        std::vector<float> buf;
        int mask = 0, w = 0;
    };

    //==============================================================================
    // VHS-Wobble: Tonhöhe schwankt langsam und unregelmäßig (Wow) plus leichtes Flattern (Flutter), beide Kanäle gleich.
    // Grundverzögerung 4 ms (immer, damit beim Ein-/Ausschalten nichts springt).
    class Wobble
    {
    public:
        void prepare (float sampleRate)
        {
            sr = sampleRate;
            for (auto* l : { &lineL, &lineR }) l->allocate (static_cast<int> (0.02f * sr) + 8);
            wowRnd.prepare (sr, 0.7f, 0x3311u);
            flutRnd.prepare (sr, 5.f, 0x7713u);
            depthS.reset (0.f);
            reset();
        }
        void reset() noexcept { lineL.clear(); lineR.clear(); }

        // depth 0..1, speed 0..1
        void process (float* l, float* r, int n, float depth, float speed) noexcept
        {
            depthS.set (depth, n);
            const float wowHz = 0.25f + 1.25f * speed, flutHz = 4.f + 8.f * speed;
            wowRnd.setRate (wowHz * 0.8f);
            const float base = 0.004f * sr;
            for (int i = 0; i < n; ++i)
            {
                const float d = depthS.next();
                wowPh += wowHz / sr;   if (wowPh >= 1.f) wowPh -= 1.f;
                flutPh += flutHz / sr; if (flutPh >= 1.f) flutPh -= 1.f;
                const auto& sine = SineTable::get();
                const float wow = 0.65f * sine (wowPh) + 0.35f * wowRnd.next();
                const float flut = 0.6f * sine (flutPh) + 0.4f * flutRnd.next();
                const float delay = base + d * (0.003f * sr * wow + 0.00007f * sr * flut);
                lineL.push (l[i]); lineR.push (r[i]);
                l[i] = lineL.read (delay);
                r[i] = lineR.read (delay);
            }
        }

    private:
        float sr = 48000.f, wowPh = 0.f, flutPh = 0.f;
        Line lineL, lineR;
        SmoothRandom wowRnd, flutRnd;
        Interp depthS;
    };

    //==============================================================================
    // Chorus / Ensemble: drei modulierte Abgriffe pro Seite, um 120 Grad versetzt
    class Chorus
    {
    public:
        void prepare (float sampleRate)
        {
            sr = sampleRate;
            for (auto* l : { &lineL, &lineR }) l->allocate (static_cast<int> (0.05f * sr) + 8);
            mixS.reset (0.f);
            reset();
        }
        void reset() noexcept { lineL.clear(); lineR.clear(); }

        // mix 0..1, rate Hz, depth 0..1
        void process (float* l, float* r, int n, float mix, float rate, float depth) noexcept
        {
            mixS.set (mix, n);
            if (mix <= 0.f && ! mixS.moving() && mixS.cur <= 0.f)
            {
                for (int i = 0; i < n; ++i) { lineL.push (l[i]); lineR.push (r[i]); }
                return;
            }
            static constexpr float baseL[3] = { 0.012f, 0.0165f, 0.0215f }, baseR[3] = { 0.0137f, 0.0188f, 0.0242f };
            const float dep = 0.0035f * sr * depth;
            const auto& sine = SineTable::get();
            for (int i = 0; i < n; ++i)
            {
                ph += rate / sr; if (ph >= 1.f) ph -= 1.f;
                lineL.push (l[i]); lineR.push (r[i]);
                float wl = 0.f, wr = 0.f;
                for (int k = 0; k < 3; ++k)
                {
                    const float o = static_cast<float> (k) / 3.f;
                    wl += lineL.read (baseL[k] * sr + dep * (0.5f + 0.5f * sine (ph + o)));
                    wr += lineR.read (baseR[k] * sr + dep * (0.5f + 0.5f * sine (ph + o + 0.25f)));
                }
                const float m = mixS.next();
                l[i] = l[i] * (1.f - 0.45f * m) + wl * (0.42f * m);
                r[i] = r[i] * (1.f - 0.45f * m) + wr * (0.42f * m);
            }
        }

    private:
        float sr = 48000.f, ph = 0.f;
        Line lineL, lineR;
        Interp mixS;
    };

    //==============================================================================
    // Ping-Pong-Delay: Echos wandern links -> rechts -> links. Zeit gleitet weich (kein Knacken beim Tempowechsel).
    // Rückkopplung mit Tiefpass (TONE) und Hochpass (kein Bassbrei).
    class PingPong
    {
    public:
        void prepare (float sampleRate)
        {
            sr = sampleRate;
            for (auto* l : { &lineL, &lineR }) l->allocate (static_cast<int> (2.6f * sr) + 8);
            timeS = -1.f;
            reset();
        }
        void reset() noexcept { lineL.clear(); lineR.clear(); lpL = lpR = hpL = hpR = hpxL = hpxR = 0.f; ix1 = iy1 = ix2 = iy2 = 0.f; }

        // fügt die Echos (mal mix) zu l/r hinzu. timeSec 0.01..2.5, feedback 0..0.95, tone 0..1 (mehr = dunkler)
        void process (float* l, float* r, int n, float mix, float timeSec, float feedback, float tone) noexcept
        {
            const float target = std::clamp (timeSec, 0.01f, 2.5f) * sr;
            if (timeS < 0.f) timeS = target;
            const float glide = 1.f - std::exp (-1.f / (0.08f * sr));
            const float lpC = std::exp (-twoPi * (16000.f * std::pow (0.12f, tone)) / sr);
            const float hpC = std::exp (-twoPi * 120.f / sr);
            const float inC = std::exp (-twoPi * 150.f / sr);
            mixS.set (mix, n);
            for (int i = 0; i < n; ++i)
            {
                timeS += (target - timeS) * glide;
                const float yl = lineL.read (std::max (2.f, timeS));
                const float yr = lineR.read (std::max (2.f, timeS));
                // Tiefpass + Hochpass in der Rückkopplung
                lpL = yr + (lpL - yr) * lpC;
                const float hl = hpC * (hpL + lpL - hpxL); hpxL = lpL; hpL = hl;
                lpR = yl + (lpR - yl) * lpC;
                const float hr = hpC * (hpR + lpR - hpxR); hpxR = lpR; hpR = hr;
                // Eingang ohne Tiefen (2 x einpolig bei 150 Hz): Echos links/rechts würden sonst den Bass breit machen
                const float x = 0.5f * (l[i] + r[i]);
                const float y1 = inC * (iy1 + x - ix1); ix1 = x; iy1 = y1;
                const float in = inC * (iy2 + y1 - ix2); ix2 = y1; iy2 = in;
                lineL.push (in + feedback * hl);
                lineR.push (hr);
                const float m = mixS.next();
                l[i] += yl * m;
                r[i] += yr * m;
            }
        }

    private:
        float sr = 48000.f, timeS = -1.f;
        Line lineL, lineR;
        float lpL = 0.f, lpR = 0.f, hpL = 0.f, hpR = 0.f, hpxL = 0.f, hpxR = 0.f;
        float ix1 = 0.f, iy1 = 0.f, ix2 = 0.f, iy2 = 0.f;
        Interp mixS;
    };

    //==============================================================================
    // Tonhöhe +1 Oktave: zwei Körner (80 ms, Hann-Fenster) lesen doppelt so schnell
    class OctaveUp
    {
    public:
        void prepare (float sampleRate)
        {
            sr = sampleRate;
            win = 0.08f * sr;
            for (auto* l : { &lineL, &lineR }) l->allocate (static_cast<int> (win * 2.f) + 16);
            reset();
        }
        void reset() noexcept { lineL.clear(); lineR.clear(); ph = 0.f; lp1 = lp2 = 0.f; }

        void process (const float* inL, const float* inR, float* outL, float* outR, int n) noexcept
        {
            const float lpC = std::exp (-twoPi * 7000.f / sr);
            for (int i = 0; i < n; ++i)
            {
                lineL.push (inL[i]); lineR.push (inR[i]);
                ph += 1.f / win; if (ph >= 1.f) ph -= 1.f;
                float a = 0.f, b = 0.f;
                for (int g = 0; g < 2; ++g)
                {
                    float p = ph + 0.5f * static_cast<float> (g);
                    if (p >= 1.f) p -= 1.f;
                    const float d = 2.f + (1.f - p) * win;            // Verzögerung sinkt -> liest schneller = höher
                    const float w = 0.5f - 0.5f * SineTable::get() (p + 0.25f);   // Hann
                    a += lineL.read (d) * w;
                    b += lineR.read (d) * w;
                }
                lp1 = a + (lp1 - a) * lpC;
                lp2 = b + (lp2 - b) * lpC;
                outL[i] = lp1;
                outR[i] = lp2;
            }
        }

    private:
        float sr = 48000.f, win = 3840.f, ph = 0.f, lp1 = 0.f, lp2 = 0.f;
        Line lineL, lineR;
    };

    //==============================================================================
    // Rückwärts: die letzten L Millisekunden werden rückwärts abgespielt (zwei überlappende Körner) - ein Anschwellen
    class Reverser
    {
    public:
        void prepare (float sampleRate)
        {
            sr = sampleRate;
            for (auto* l : { &lineL, &lineR }) l->allocate (static_cast<int> (4.2f * sr) + 16);
            reset();
        }
        void reset() noexcept { lineL.clear(); lineR.clear(); ph = 0.f; }

        void process (const float* inL, const float* inR, float* outL, float* outR, int n, float lengthSec) noexcept
        {
            const float L = std::clamp (lengthSec, 0.05f, 2.f) * sr;
            for (int i = 0; i < n; ++i)
            {
                lineL.push (inL[i]); lineR.push (inR[i]);
                ph += 1.f / L; if (ph >= 1.f) ph -= 1.f;
                float a = 0.f, b = 0.f;
                for (int g = 0; g < 2; ++g)
                {
                    float p = ph + 0.5f * static_cast<float> (g);
                    if (p >= 1.f) p -= 1.f;
                    const float d = 1.f + 2.f * p * L;                  // spielt das gerade Gehörte rückwärts
                    const float w = 0.5f - 0.5f * SineTable::get() (p + 0.25f);
                    a += lineL.read (d) * w;
                    b += lineR.read (d) * w;
                }
                outL[i] = a;
                outR[i] = b;
            }
        }

    private:
        float sr = 48000.f, ph = 0.f;
        Line lineL, lineR;
    };

    //==============================================================================
    // LFO mit einfachen Formen; Phase frei oder vom Song-Takt gesetzt
    struct Lfo
    {
        int shape = 0;            // 0 Sinus, 1 Dreieck, 2 Säge, 3 Rechteck (weich), 4 Zufall (weich)
        float phase = 0.f, rnd = 0.f, rndFrom = 0.f, rndTo = 0.f;
        Rng rng { 0x1f2e3du };

        // Wert -1..1 an der aktuellen Phase
        float value() const noexcept
        {
            switch (shape)
            {
                case 1: return 1.f - 4.f * std::abs (phase - 0.5f);
                case 2: return 1.f - 2.f * phase;
                case 3: return fastTanh (6.f * SineTable::get() (phase));
                case 4: { const float t = phase * phase * (3.f - 2.f * phase); return rndFrom + (rndTo - rndFrom) * t; }
                default: return SineTable::get() (phase);
            }
        }
        void advance (float cycles) noexcept
        {
            phase += cycles;
            while (phase >= 1.f) { phase -= 1.f; rndFrom = rndTo; rndTo = rng.bi(); }
        }
        void setPhase (float p) noexcept
        {
            p -= std::floor (p);
            if (p < phase - 0.5f) { rndFrom = rndTo; rndTo = rng.bi(); }
            phase = p;
        }
    };
}
