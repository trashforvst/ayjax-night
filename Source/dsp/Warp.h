#pragma once

#include <array>
#include <cmath>
#include <vector>
#include "DspUtil.h"
#include "Effects.h"
#include "Oscillators.h"

// WARP - ein Effekt-Platz, sechs sehr unterschiedliche Effekte (nach dem Chorus, vor Delay und Hall):
//   PHASER   6 Allpass-Stufen, Kerben wandern (Stereo um 90 Grad versetzt), AMOUNT = Weite + Rückkopplung
//   AUTOPAN  Lautstärke wandert gegenläufig links/rechts (klassisches Stereo-Vibrato des E-Pianos), AMOUNT = Tiefe
//   RING     Ringmodulator, AMOUNT = Trägerfrequenz 30 Hz .. 2.7 kHz (metallisch, glockig, kaputt)
//   COMB     Kammfilter-Resonator, AMOUNT = Tonhöhe der Resonanz 40 Hz .. 1.8 kHz, RATE bewegt sie leicht
//   SHIFT    Frequenz-Verschiebung (nicht harmonisch!), links nach oben, rechts nach unten, leichte Spirale
//   STUTTER  im Takt: ein Stück (Notenwert) wird mit Wahrscheinlichkeit AMOUNT wiederholt (höchstens 3x), manchmal doppelt so schnell
// Umschalten des Effekts blendet kurz aus und ein (kein Knacken). Alle Puffer in prepare().
namespace ayx::dsp
{
    class Warp
    {
    public:
        enum Type { Off = 0, Phaser, AutoPan, Ring, Comb, Shift, Stutter, NumTypes };

        void prepare (float sampleRate)
        {
            sr = sampleRate;
            const int combLen = static_cast<int> (sr / 30.f) + 16;
            combL.allocate (combLen); combR.allocate (combLen);
            const int stLen = static_cast<int> (2.2f * sr) + 16;
            stL.allocate (stLen); stR.allocate (stLen);
            reset();
        }

        void reset() noexcept
        {
            combL.clear(); combR.clear(); stL.clear(); stR.clear();
            for (auto& s : apL) s = {};
            for (auto& s : apR) s = {};
            fbL = fbR = 0.f; combLpL = combLpR = 0.f;
            for (auto& h : hil) h = {};
            shPh = 0.f; shFbL = shFbR = 0.f;
            lfoPh = 0.f; carPh = 0.f;
            stCount = 0; stRepeat = false; stSub = 1; stFade = 1.f; stReps = 3;
            gate = 0.f; cur = Off;
        }

        // type: Type, amount/mix 0..1, rateHz: LFO-Tempo, sliceSamples: Länge eines Stutter-Stücks,
        // slicePhase: Position im Raster 0..1 (aus der Songposition) oder < 0 = frei laufen
        void process (float* l, float* r, int n, int type, float amount, float rateHz, float mix, float sliceSamples, float slicePhase) noexcept
        {
            type = std::clamp (type, 0, NumTypes - 1);
            const float fadeStep = 1.f / (0.012f * sr);
            if (cur == Off && type == Off) return;
            amountS = amount; mixT = mix;

            if (type != cur && gate <= 0.f) { resetState(); cur = type; }
            const float gateTarget = (type == cur && cur != Off) ? 1.f : 0.f;

            const auto& sine = SineTable::get();
            const float lfoInc = rateHz / sr;

            // Raster für STUTTER
            const int slice = std::clamp (static_cast<int> (sliceSamples), static_cast<int> (0.03f * sr), stL.size() / 2 - 8);
            if (cur == Stutter && slicePhase >= 0.f)
            {
                const int want = static_cast<int> (slicePhase * static_cast<float> (slice)) % slice;
                if (std::abs (want - stCount) > 256) stCount = want;           // Songposition gesprungen: neu einrasten
            }

            for (int i = 0; i < n; ++i)
            {
                gate = std::clamp (gate + (gateTarget > gate ? fadeStep : -fadeStep), 0.f, 1.f);
                mixS += 0.002f * (mixT - mixS);
                const float dl = l[i], dr = r[i];
                float wl = dl, wr = dr;
                lfoPh += lfoInc; if (lfoPh >= 1.f) lfoPh -= 1.f;

                switch (cur)
                {
                    case Phaser:
                    {
                        if ((i & 7) == 0)
                        {
                            const float fmax = 150.f * std::exp2 (1.f + amountS * 5.f);
                            const float a0 = coef (150.f * std::pow (fmax / 150.f, 0.5f + 0.5f * sine (lfoPh)));
                            const float a1 = coef (150.f * std::pow (fmax / 150.f, 0.5f + 0.5f * sine (lfoPh + 0.25f)));
                            apCoefL = a0; apCoefR = a1;
                        }
                        const float fb = 0.25f + 0.45f * amountS;
                        float xl = dl + fbL * fb, xr = dr + fbR * fb;
                        for (int k = 0; k < 6; ++k) { xl = apL[static_cast<size_t> (k)].run (xl, apCoefL); xr = apR[static_cast<size_t> (k)].run (xr, apCoefR); }
                        fbL = flush (xl); fbR = flush (xr);
                        wl = 0.7071f * (dl + xl); wr = 0.7071f * (dr + xr);
                        break;
                    }
                    case AutoPan:
                    {
                        const float s = sine (lfoPh), d = amountS;
                        const float mk = 1.f / (1.f - 0.5f * d);
                        wl = dl * (1.f - d * (0.5f + 0.5f * s)) * mk;
                        wr = dr * (1.f - d * (0.5f - 0.5f * s)) * mk;
                        break;
                    }
                    case Ring:
                    {
                        const float fc = 30.f * std::exp2 (amountS * 6.5f) * (1.f + 0.04f * sine (lfoPh));
                        carPh += fc / sr; if (carPh >= 1.f) carPh -= 1.f;
                        wl = dl * sine (carPh) * 1.41f;
                        wr = dr * sine (carPh + 0.06f) * 1.41f;
                        break;
                    }
                    case Comb:
                    {
                        const float f = 40.f * std::exp2 (amountS * 5.5f) * (1.f + 0.025f * sine (lfoPh));
                        const float dL = std::clamp (sr / f, 2.f, static_cast<float> (combL.size() - 4));
                        const float dR = std::clamp (sr / (f * 1.007f), 2.f, static_cast<float> (combR.size() - 4));
                        const float yl = combL.read (dL), yr = combR.read (dR);
                        combLpL += 0.55f * (yl - combLpL); combLpR += 0.55f * (yr - combLpR);
                        combL.push (flush (dl * 0.5f + combLpL * 0.9f));
                        combR.push (flush (dr * 0.5f + combLpR * 0.9f));
                        wl = yl * 0.7f; wr = yr * 0.7f;
                        break;
                    }
                    case Shift:
                    {
                        const float hz = 1.f + amountS * amountS * 420.f;
                        shPh += hz / sr; if (shPh >= 1.f) shPh -= 1.f;
                        const float c = sine (shPh + 0.25f), s = sine (shPh);
                        const float fb = 0.3f * amountS;
                        float iL, qL, iR, qR;
                        hilbert (hil[0], hil[1], dl + shFbL * fb, iL, qL);
                        hilbert (hil[2], hil[3], dr + shFbR * fb, iR, qR);
                        wl = iL * c + qL * s;           // nach oben
                        wr = iR * c - qR * s;           // nach unten
                        shFbL = flush (wl); shFbR = flush (wr);
                        break;
                    }
                    case Stutter:
                    {
                        if (stCount == 0)
                        {
                            // neues Stück: wiederholen oder durchlassen?
                            // höchstens drei Wiederholungen hintereinander, dann wieder ein frisches Stück (bleibt nie hängen)
                            const bool rep = stReps < 3 && rng.uni() < amountS;
                            stReps = rep ? stReps + 1 : 0;
                            if (rep != stRepeat && ! rep) stFade = 0.f;               // zurück zum Original: kurz einblenden
                            stSub = rep && rng.uni() < amountS * 0.45f ? 2 : 1;      // manchmal doppelt so schnell
                            stRepeat = rep;
                        }
                        float ol, orr;
                        if (stRepeat)
                        {
                            // das vorige Stück noch einmal (der Puffer hält die Ausgabe -> mehrfaches Wiederholen bleibt gleich)
                            const int len = std::max (1, slice / stSub);
                            const int pos = stCount % len;
                            const int d = std::clamp (slice + stCount - 1 - pos, 1, stL.size() - 2);
                            const int edge = std::min (pos, len - 1 - pos);
                            const float e = std::min (1.f, static_cast<float> (edge) / (0.003f * sr));
                            ol = stL.at (d) * e; orr = stR.at (d) * e;
                        }
                        else
                        {
                            stFade = std::min (1.f, stFade + 1.f / (0.003f * sr));
                            ol = dl * stFade; orr = dr * stFade;
                        }
                        stL.push (ol); stR.push (orr);
                        wl = ol; wr = orr;
                        if (++stCount >= slice) stCount = 0;
                        break;
                    }
                    default: break;
                }

                const float m = mixS * gate;
                l[i] = dl + (wl - dl) * m;
                r[i] = dr + (wr - dr) * m;
            }
            if (type == Off && gate <= 0.f) { resetState(); cur = Off; }
        }

    private:
        struct Ap1
        {
            float z = 0.f;
            float run (float x, float a) noexcept { const float y = a * x + z; z = x - a * y; return y; }
        };
        // ein Zweig des 90-Grad-Netzwerks (4 Allpässe 2. Ordnung in z^-2)
        struct HilBranch
        {
            std::array<float, 4> x1 {}, x2 {}, y1 {}, y2 {};
            float d = 0.f;
            float run (float x, const float* a) noexcept
            {
                for (size_t k = 0; k < 4; ++k)
                {
                    const float y = a[k] * (x + y2[k]) - x2[k];
                    x2[k] = x1[k]; x1[k] = x; y2[k] = y1[k]; y1[k] = y;
                    x = y;
                }
                return x;
            }
        };

        void hilbert (HilBranch& a, HilBranch& b, float x, float& i, float& q) noexcept
        {
            static constexpr float ca[4] = { 0.6923878f * 0.6923878f, 0.9360654322959f * 0.9360654322959f, 0.9882295226860f * 0.9882295226860f, 0.9987488452737f * 0.9987488452737f };
            static constexpr float cb[4] = { 0.4021921162426f * 0.4021921162426f, 0.8561710882420f * 0.8561710882420f, 0.9722909545651f * 0.9722909545651f, 0.9952884791278f * 0.9952884791278f };
            i = a.run (x, ca);
            const float qb = b.run (x, cb);
            q = b.d; b.d = qb;           // ein Takt Verzögerung im zweiten Zweig
        }

        float coef (float fc) const noexcept
        {
            const float t = std::tan (pi * std::min (fc, 0.45f * sr) / sr);
            return (t - 1.f) / (t + 1.f);
        }
        static float flush (float x) noexcept { return std::abs (x) < 1.0e-20f ? 0.f : x; }

        void resetState() noexcept
        {
            combL.clear(); combR.clear(); stL.clear(); stR.clear();
            for (auto& s : apL) s = {};
            for (auto& s : apR) s = {};
            for (auto& h : hil) h = {};
            fbL = fbR = combLpL = combLpR = shFbL = shFbR = 0.f;
            stCount = 0; stRepeat = false; stSub = 1; stFade = 1.f; stReps = 3;
        }

        float sr = 48000.f;
        int cur = Off;
        float gate = 0.f, mixS = 0.f, mixT = 0.f, amountS = 0.5f;
        float lfoPh = 0.f, carPh = 0.f, shPh = 0.f;
        std::array<Ap1, 6> apL {}, apR {};
        float apCoefL = 0.f, apCoefR = 0.f, fbL = 0.f, fbR = 0.f;
        Line combL, combR, stL, stR;
        float combLpL = 0.f, combLpR = 0.f;
        std::array<HilBranch, 4> hil {};
        float shFbL = 0.f, shFbR = 0.f;
        int stCount = 0, stSub = 1, stReps = 3;
        bool stRepeat = false;
        float stFade = 1.f;
        Rng rng { 0x51ed27u };
    };
}
