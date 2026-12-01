#include "PluckEngine.h"

#include <algorithm>
#include <cmath>
#include <complex>

namespace ayx
{
    namespace
    {
        constexpr float minFreq = 20.f;
        constexpr float outGain = 2.8f;       // +9 dB: gleiche Lautheit wie BELL (gemessen, LUFS)

        // Laufzeit (Proben) des Allpasses (eta + z^-1) / (1 + eta z^-1) bei Kreisfrequenz w
        float allpassDelay (float eta, float w) noexcept
        {
            const std::complex<float> z1 = std::polar (1.f, -w);
            const auto h = (eta + z1) / (1.f + eta * z1);
            return -std::arg (h) / w;
        }

        // Loop-Tiefpass y = (1-a) x + a y[-1]: Betrag und Laufzeit bei w
        float lpMag (float a, float w) noexcept   { return (1.f - a) / std::sqrt (1.f - 2.f * a * std::cos (w) + a * a); }
        float lpDelay (float a, float w) noexcept { return std::atan2 (a * std::sin (w), 1.f - a * std::cos (w)) / w; }
    }

    void PluckEngine::prepare (float sampleRate)
    {
        sr = sampleRate;
        int size = 1;
        while (size < static_cast<int> (sr / minFreq) + 8) size <<= 1;
        work.assign (static_cast<size_t> (48000.f / minFreq) + 8, 0.f);
        for (auto& s : strings)
        {
            s.buf.assign (static_cast<size_t> (size), 0.f);
            s.exc.assign (static_cast<size_t> (size), 0.f);
            s.mask = size - 1;
            s.dc.prepare (sr);
        }
        strings[0].detune = 0.99913f;       // -1.5 Cent
        strings[1].detune = 1.00087f;       // +1.5 Cent
        reset();
    }

    void PluckEngine::reset()
    {
        for (auto& s : strings)
        {
            std::fill (s.buf.begin(), s.buf.end(), 0.f);
            s.w = 0; s.apX1 = s.apY1 = s.lpZ = 0.f;
            s.dc.reset();
        }
        excLen = excPos = 0;
        level = 0.f;
        quietSamples = 0;
        lastF = -1.f;
    }

    void PluckEngine::makeExcitation (String& s, int len, const EngineParams& p, std::uint32_t seed) noexcept
    {
        // Der Anzupf-Impuls wird immer bei 48 kHz entworfen und dann auf die echte Abtastrate umgerechnet:
        // so klingt derselbe Ton bei 44.1, 48, 96 und 192 kHz gleich.
        constexpr float designRate = 48000.f;
        const float f0 = sr / static_cast<float> (len);
        const int n48 = std::clamp (static_cast<int> (std::round (designRate / f0)), 2, static_cast<int> (work.size()) - 2);

        dsp::Rng rng (seed);
        // Helligkeit des Anzupfens: weniger Dämpfung, mehr Anschlag = heller
        const float bright = dsp::clamp01 (0.2f + 0.55f * (1.f - p.pluckDamp) + 0.35f * p.velBright + 0.2f * vel);
        const float fc = std::min (0.45f * designRate, std::max (400.f * std::pow (40.f, bright), 2.f * f0));
        const float a = std::exp (-dsp::twoPi * fc / designRate);
        const float pos = 0.04f + 0.46f * dsp::clamp01 (p.pluckPick);
        const int pk = std::max (1, static_cast<int> (std::round (pos * static_cast<float> (n48))));

        float z1 = 0.f, z2 = 0.f;
        for (int i = 0; i < n48; ++i)
        {
            z1 = (1.f - a) * rng.bi() + a * z1;
            z2 = (1.f - a) * z1 + a * z2;
            // weicher Puls (Halbwelle über die Anzupf-Strecke): runder Grundton, Kalimba-artiger Kern
            const float pulse = i < pk ? std::sin (dsp::pi * static_cast<float> (i) / static_cast<float> (pk)) : 0.f;
            work[static_cast<size_t> (i)] = z2 * 2.2f + pulse * (0.35f + 0.4f * (1.f - bright));
        }
        // Kammfilter: Anzupf-Position (Teiltöne mit Knoten an dieser Stelle fehlen)
        for (int i = n48 - 1; i >= pk; --i)
            work[static_cast<size_t> (i)] -= work[static_cast<size_t> (i - pk)];

        float mean = 0.f, peak = 1.0e-6f;
        for (int i = 0; i < n48; ++i) mean += work[static_cast<size_t> (i)];
        mean /= static_cast<float> (n48);
        for (int i = 0; i < n48; ++i) { work[static_cast<size_t> (i)] -= mean; peak = std::max (peak, std::abs (work[static_cast<size_t> (i)])); }
        const float norm = 0.55f / peak;
        for (int i = 0; i < n48; ++i)
        {
            const float edge = std::min (1.f, std::min (static_cast<float> (i + 1), static_cast<float> (n48 - i)) / 3.f);   // weicher Rand
            work[static_cast<size_t> (i)] *= norm * edge;
        }
        work[static_cast<size_t> (n48)] = 0.f;

        // auf die echte Rate umrechnen (linear interpoliert)
        const float step = static_cast<float> (n48) / static_cast<float> (len);
        for (int i = 0; i < len; ++i)
        {
            const float x = static_cast<float> (i) * step;
            const int k = static_cast<int> (x);
            const float t = x - static_cast<float> (k);
            s.exc[static_cast<size_t> (i)] = work[static_cast<size_t> (k)] + (work[static_cast<size_t> (k + 1)] - work[static_cast<size_t> (k)]) * t;
        }
        // exakt ohne Gleichanteil: sonst bleibt er in der Saite stehen (die Schleife lässt Gleichspannung fast ungedämpft durch)
        float m2 = 0.f;
        for (int i = 0; i < len; ++i) m2 += s.exc[static_cast<size_t> (i)];
        m2 /= static_cast<float> (len);
        for (int i = 0; i < len; ++i) s.exc[static_cast<size_t> (i)] -= m2;
    }

    void PluckEngine::start (float freqHz, float velocity, const EngineParams& p, bool legato)
    {
        vel = std::clamp (velocity, 0.f, 1.f);
        const float f = std::max (minFreq, freqHz);
        const int len = std::clamp (static_cast<int> (std::round (sr / f)), 2, static_cast<int> (strings[0].exc.size()) - 1);

        if (! legato)
        {
            for (auto& s : strings)
            {
                std::fill (s.buf.begin(), s.buf.end(), 0.f);
                s.apX1 = s.apY1 = s.lpZ = 0.f;
                s.dc.reset();
            }
        }

        // gleiche Taste = gleicher Anzupf-Impuls (gleichmäßiger Klang); jede Saite hat ihr eigenes Rauschen
        const auto pitchKey = static_cast<std::uint32_t> (std::round (f * 4.f));
        makeExcitation (strings[0], len, p, 0x1234567u * pitchKey + 17u);
        makeExcitation (strings[1], len, p, 0x7654321u * pitchKey + 91u);
        excLen = len;
        excPos = 0;
        quietSamples = 0;
        level = 1.f;
        lastF = -1.f;
        for (auto& s : strings) tune (s, f, p);
    }

    void PluckEngine::tune (String& s, float freqHz, const EngineParams& p) noexcept
    {
        const float f = std::clamp (freqHz * s.detune, minFreq, sr * 0.45f);
        const float w = dsp::twoPi * f / sr;
        const float period = sr / f;

        // Dämpfung als Grenzfrequenz des Schleifen-Tiefpasses, gemessen in Teiltönen des Grundtons:
        // DAMP 0 = erst ab dem ~48. Teilton, DAMP 100 = schon ab dem ~1.2. Teilton (weich, dumpf).
        // In Hz gerechnet -> gleicher Klang bei 44.1 / 48 / 96 / 192 kHz.
        const float harmonics = 1.2f * std::pow (40.f, 1.f - dsp::clamp01 (p.pluckDamp));
        const float fcLoop = std::clamp (f * harmonics, 30.f, 0.45f * sr);
        s.lpA = std::exp (-dsp::twoPi * fcLoop / sr);

        // Ausklingzeit: Rückkopplung so, dass der Grundton nach T60 um 60 dB gefallen ist
        const float t60 = std::max (0.05f, p.pluckDecay) * std::clamp (std::pow (220.f / f, 0.2f), 0.5f, 1.6f);
        const float target = std::pow (10.f, -3.f / (t60 * f));
        constexpr float gMax = 0.99995f;            // Schleifenverstärkung bei Gleichspannung muss < 1 bleiben (stabil)
        // Der Tiefpass darf den Grundton pro Periode nur so weit dämpfen, dass T60 erreichbar bleibt (sonst sterben hohe Töne sofort):
        // (1-a)^2 >= t (1 - 2 a cos w + a^2)  ->  a <= kleinere Wurzel
        const float need = std::min (0.999999f, target / gMax);
        if (lpMag (s.lpA, w) < need)
        {
            const float t = need * need, c = std::cos (w);
            const float A = 1.f - t, B = 1.f - t * c;
            const float disc = std::max (0.f, B * B - A * A);
            s.lpA = std::clamp ((B - std::sqrt (disc)) / std::max (1.0e-9f, A), 0.f, s.lpA);
        }
        s.g = std::min (gMax, target / std::max (1.0e-3f, lpMag (s.lpA, w)));

        // Feinstimmung: Gesamtlaufzeit = Periode
        const float rest = period - lpDelay (s.lpA, w);
        int m = static_cast<int> (std::floor (rest - 0.5f));
        m = std::clamp (m, 1, s.mask - 2);
        float d = rest - static_cast<float> (m);
        float eta = (1.f - d) / (1.f + d);
        // Korrektur mit der echten Allpass-Laufzeit bei der Grundfrequenz (wichtig für hohe Töne)
        const float want = d;
        for (int it = 0; it < 4; ++it)
        {
            const float err = allpassDelay (eta, w) - want;
            if (std::abs (err) < 1.0e-5f) break;
            d = std::clamp (d - err, 0.05f, 1.95f);
            eta = (1.f - d) / (1.f + d);
        }
        s.m = m;
        s.eta = eta;
    }

    void PluckEngine::render (float* l, float* r, int n, float freqHz, const EngineParams& p) noexcept
    {
        if (std::abs (freqHz - lastF) > 1.0e-4f * freqHz || std::abs (p.pluckDamp - lastDamp) > 1.0e-4f || std::abs (p.pluckDecay - lastDecay) > 1.0e-4f)
        {
            lastF = freqHz; lastDamp = p.pluckDamp; lastDecay = p.pluckDecay;
            for (auto& s : strings) tune (s, freqHz, p);
        }

        float* outs[2] = { l, r };
        float chunkPeak = 0.f;
        const int e0 = excPos;

        for (size_t si = 0; si < 2; ++si)
        {
            auto& s = strings[si];
            float* out = outs[si];
            int ep = e0;
            float* buf = s.buf.data();
            const float a = s.lpA, g = s.g, eta = s.eta;
            float apX1 = s.apX1, apY1 = s.apY1, lpZ = s.lpZ;
            int w = s.w;

            for (int i = 0; i < n; ++i)
            {
                const float x = ep < excLen ? s.exc[static_cast<size_t> (ep)] : 0.f;
                ++ep;
                const float rd = buf[(w - s.m) & s.mask];
                const float ap = eta * rd + apX1 - eta * apY1;
                apX1 = rd; apY1 = ap;
                lpZ = (1.f - a) * ap + a * lpZ;
                const float y = x + g * lpZ;
                buf[w] = y;
                w = (w + 1) & s.mask;
                const float o = s.dc.process (y) * outGain;
                out[i] = o;
                chunkPeak = std::max (chunkPeak, std::abs (o));
            }
            s.apX1 = apX1; s.apY1 = apY1; s.lpZ = lpZ; s.w = w;
        }
        excPos = std::min (excLen, e0 + n);

        // Saiten teilweise gemischt: breit, aber monotauglich
        for (int i = 0; i < n; ++i)
        {
            const float a = l[i], b = r[i];
            l[i] = 0.75f * a + 0.25f * b;
            r[i] = 0.25f * a + 0.75f * b;
        }

        level = chunkPeak;
        if (excPos >= excLen && chunkPeak < 3.0e-5f) quietSamples += n;
        else quietSamples = 0;
    }

    bool PluckEngine::silent() const noexcept
    {
        return excPos >= excLen && quietSamples > static_cast<int> (0.05f * sr);
    }
}
