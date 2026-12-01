#pragma once

#include <array>
#include <vector>
#include "DspUtil.h"

// Hall: Feedback-Delay-Netzwerk mit 8 Leitungen (Hadamard-Matrix), davor Vorverzögerung und Diffusion.
// Getrennte Anteile: frühe Reflexionen (Abgriffe aus der Vorverzögerung) und später Nachhall (FDN).
// Leitungslängen sind leicht moduliert (kein metallisches Klingeln), Dämpfung pro Leitung (einpoliger Tiefpass),
// Nachhallzeit T60 wird pro Leitung exakt in eine Rückkopplung umgerechnet.
// Alle Puffer werden in prepare() für die größte Raumgröße angelegt; process() fordert keinen Speicher an.
namespace ayx::dsp
{
    class Reverb
    {
    public:
        static constexpr int numLines = 8;

        struct Params
        {
            float size = 0.5f;          // 0..1 (Leitungslängen)
            float decay = 1.5f;         // T60 in Sekunden
            float dampHz = 6000.f;      // Dämpfung im Nachhall
            float diffusion = 0.7f;     // 0..1
            float predelayMs = 10.f;
            float early = 0.5f;         // Pegel frühe Reflexionen
            float late = 1.f;           // Pegel Nachhall
            float width = 1.f;          // 0 = mono .. 1 = breit
            float modDepth = 0.3f;      // 0..1
            float erSpread = 1.f;       // Zeitstreckung der frühen Reflexionen (Raumgröße)
        };

        // maxLineMs: längste Leitung bei size = 1; maxPredelayMs: inkl. frühe Reflexionen
        void prepare (float sampleRate, float maxLineMsIn, float maxPredelayMsIn, std::uint32_t seed)
        {
            sr = sampleRate;
            maxLineMs = maxLineMsIn;
            maxPredelayMs = maxPredelayMsIn;

            static constexpr std::array<float, numLines> base { 0.4303f, 0.5034f, 0.5604f, 0.6499f, 0.7232f, 0.8127f, 0.9104f, 1.f };
            for (size_t i = 0; i < numLines; ++i)
            {
                baseLen[i] = base[i] * maxLineMs * 0.001f * sr;
                lines[i].allocate (static_cast<int> (baseLen[i]) + 64);
            }

            histL.allocate (static_cast<int> ((maxPredelayMs + 120.f) * 0.001f * sr) + 8);
            histR.allocate (histL.size());

            static constexpr std::array<float, 4> apMs { 4.771f, 3.595f, 12.73f, 9.307f };
            for (size_t i = 0; i < 4; ++i)
            {
                apLen[i] = std::max (2, static_cast<int> (apMs[i] * 0.001f * sr));
                apL[i].allocate (apLen[i] + 2);
                apR[i].allocate (apLen[i] + 2);
            }

            Rng rng (seed);
            for (size_t i = 0; i < numLines; ++i)
            {
                const float rate = 0.07f + 0.11f * static_cast<float> (i) + rng.range (0.f, 0.05f);
                const float w = twoPi * rate / sr;
                rotC[i] = std::cos (w); rotS[i] = std::sin (w);
                oscS[i] = std::sin (rng.range (0.f, twoPi)); oscC[i] = std::cos (std::asin (oscS[i]));
            }

            sizeSmooth.setCutoff (2.5f, sr);
            for (auto* o : { &predelaySmooth, &erSmooth, &lateSmooth, &earlySmooth }) o->setCutoff (6.f, sr);
            reset();
        }

        void reset() noexcept
        {
            for (auto& l : lines) l.clear();
            histL.clear(); histR.clear();
            for (auto& a : apL) a.clear();
            for (auto& a : apR) a.clear();
            for (auto& d : damp) d.reset();
            erDampL.reset(); erDampR.reset();
            sizeSmooth.reset (lenFactorTarget());
            predelaySmooth.reset (std::max (1.f, prm.predelayMs * 0.001f * sr));
            erSmooth.reset (std::clamp (prm.erSpread, 0.2f, 1.f) * 0.001f * sr);
            lateSmooth.reset (prm.late * 0.42f);
            earlySmooth.reset (prm.early);
        }

        void setParams (const Params& p) noexcept
        {
            prm = p;
            prm.size = clamp01 (p.size);
            for (auto& d : damp) d.setCutoff (prm.dampHz, sr);
            erDampL.setCutoff (std::min (prm.dampHz * 1.5f, sr * 0.45f), sr);
            erDampR.setCutoff (std::min (prm.dampHz * 1.5f, sr * 0.45f), sr);
            apGain = 0.45f + 0.3f * clamp01 (prm.diffusion);
        }

        // Nur das Hallsignal (100 % nass) nach outL/outR. Eingang und Ausgang dürfen nicht dieselben Puffer sein.
        void process (const float* inL, const float* inR, float* outL, float* outR, int n) noexcept
        {
            const float predelayTarget = std::clamp (prm.predelayMs * 0.001f * sr, 1.f, static_cast<float> (histL.size() - 4) - 0.12f * sr);
            const float modAmt = prm.modDepth * 6.f * (sr / 48000.f);
            const float erTarget = std::clamp (prm.erSpread, 0.2f, 1.f) * 0.001f * sr;

            for (int n0 = 0; n0 < n; ++n0)
            {
                const float lf = sizeSmooth.process (lenFactorTarget());
                // Vorverzögerung, Abgriffe und Pegel gleiten (kein Sprung beim Drehen)
                const float predelay = predelaySmooth.process (predelayTarget);
                const float erScale = erSmooth.process (erTarget);
                const float lateGain = lateSmooth.process (prm.late * 0.42f);
                const float earlyGain = earlySmooth.process (prm.early);

                // Rückkopplung pro Leitung aus T60 (einmal pro Probe ist zu teuer: nur wenn sich die Länge bewegt)
                if (((n0 & 31) == 0 || lastLf < 0.f) && (std::abs (lf - lastLf) > 1.0e-4f || std::abs (prm.decay - lastDecay) > 1.0e-4f))
                {
                    lastLf = lf; lastDecay = prm.decay;
                    const float t60 = std::max (0.05f, prm.decay);
                    for (size_t i = 0; i < numLines; ++i)
                        fb[i] = std::pow (10.f, -3.f * (baseLen[i] * lf) / (t60 * sr));
                }

                const float xl = inL[n0], xr = inR[n0];
                histL.push (xl); histR.push (xr);

                // Vorverzögerung
                float pl = histL.readFrac (predelay), pr = histR.readFrac (predelay);

                // frühe Reflexionen: Abgriffe hinter der Vorverzögerung
                float el = 0.f, er = 0.f;
                for (size_t t = 0; t < numTaps; ++t)
                {
                    el += tapGain[t] * histL.readFrac (predelay + tapMsL[t] * erScale);
                    er += tapGain[t] * histR.readFrac (predelay + tapMsR[t] * erScale);
                }
                el = erDampL.process (el * 0.6f);
                er = erDampR.process (er * 0.6f);

                // Diffusion: vier Allpässe in Reihe
                for (size_t a = 0; a < 4; ++a)
                {
                    pl = allpass (apL[a], apLen[a], pl);
                    pr = allpass (apR[a], apLen[a], pr);
                }

                // FDN lesen (moduliert), dämpfen
                std::array<float, numLines> y {};
                for (size_t i = 0; i < numLines; ++i)
                {
                    // Quadratur-Oszillator: billige Sinus-Modulation
                    const float s = oscS[i] * rotC[i] + oscC[i] * rotS[i];
                    const float c = oscC[i] * rotC[i] - oscS[i] * rotS[i];
                    oscS[i] = s; oscC[i] = c;

                    const float len = std::clamp (baseLen[i] * lf + s * modAmt, 4.f, static_cast<float> (lines[i].size() - 4));
                    y[i] = damp[i].process (lines[i].readFrac (len));
                }

                // Ausgang: gerade Leitungen links, ungerade rechts (dekorreliert, nicht gegenphasig: monotauglich)
                float ol = 0.f, orr = 0.f;
                for (size_t i = 0; i < numLines; i += 2)
                {
                    ol  += y[i] + 0.25f * y[i + 1];
                    orr += y[i + 1] + 0.25f * y[i];
                }

                hadamard (y);

                const float injL = (pl + el * 0.35f) * 0.5f, injR = (pr + er * 0.35f) * 0.5f;
                for (size_t i = 0; i < numLines; ++i)
                {
                    const float inj = (i & 1u) == 0 ? injL : injR;
                    const float sign = (i & 2u) == 0 ? 1.f : -1.f;
                    lines[i].push (y[i] * fb[i] + inj * sign);
                }

                float wl = ol * lateGain + el * earlyGain;
                float wr = orr * lateGain + er * earlyGain;

                // Breite (Mitte/Seite)
                const float mid = 0.5f * (wl + wr), side = 0.5f * (wl - wr) * prm.width;
                outL[n0] = mid + side;
                outR[n0] = mid - side;
            }
        }

    private:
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
            void clear() noexcept { std::fill (buf.begin(), buf.end(), 0.f); w = 0; }
            int size() const noexcept { return mask + 1; }
            void push (float v) noexcept { w = (w + 1) & mask; buf[static_cast<size_t> (w)] = v; }
            float read (int d) const noexcept { return buf[static_cast<size_t> ((w - d) & mask)]; }
            // Verzögerung d (>= 0) in Proben hinter dem zuletzt geschriebenen Wert, linear interpoliert
            float readFrac (float d) const noexcept
            {
                const int di = static_cast<int> (d);           // d >= 0: abschneiden = abrunden (schneller als std::floor)
                const float t = d - static_cast<float> (di);
                const float a = buf[static_cast<size_t> ((w - di) & mask)];
                const float b = buf[static_cast<size_t> ((w - di - 1) & mask)];
                return a + (b - a) * t;
            }

            std::vector<float> buf;
            int mask = 0, w = 0;
        };

        float allpass (Line& l, int len, float x) noexcept
        {
            const float d = l.read (len - 1);
            const float v = x + apGain * d;
            l.push (v);
            return d - apGain * v;
        }

        static void hadamard (std::array<float, numLines>& v) noexcept
        {
            for (size_t h = 1; h < numLines; h <<= 1)
                for (size_t i = 0; i < numLines; i += h * 2)
                    for (size_t j = i; j < i + h; ++j)
                    {
                        const float a = v[j], b = v[j + h];
                        v[j] = a + b; v[j + h] = a - b;
                    }
            constexpr float norm = 0.35355339f;   // 1/sqrt(8)
            for (auto& x : v) x *= norm;
        }

        float lenFactorTarget() const noexcept { return 0.12f + 0.88f * prm.size; }

        static constexpr size_t numTaps = 10;
        static constexpr std::array<float, numTaps> tapMsL { 7.1f, 11.9f, 17.3f, 24.1f, 31.7f, 39.2f, 48.5f, 59.3f, 71.9f, 86.3f };
        static constexpr std::array<float, numTaps> tapMsR { 8.3f, 13.1f, 19.7f, 26.9f, 33.4f, 42.8f, 51.1f, 62.7f, 75.4f, 91.7f };
        static constexpr std::array<float, numTaps> tapGain { 0.82f, -0.71f, 0.66f, -0.58f, 0.52f, 0.47f, -0.41f, 0.36f, -0.31f, 0.27f };

        float sr = 48000.f, maxLineMs = 100.f, maxPredelayMs = 50.f;
        Params prm;
        std::array<Line, numLines> lines;
        std::array<float, numLines> baseLen {}, fb {}, rotC {}, rotS {}, oscS {}, oscC {};
        std::array<OnePole, numLines> damp;
        std::array<Line, 4> apL, apR;
        std::array<int, 4> apLen {};
        float apGain = 0.6f;
        Line histL, histR;
        OnePole erDampL, erDampR, sizeSmooth, predelaySmooth, erSmooth, lateSmooth, earlySmooth;
        float lastLf = -1.f, lastDecay = -1.f;
    };
}
