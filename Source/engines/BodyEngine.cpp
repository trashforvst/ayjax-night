#include "BodyEngine.h"

#include <algorithm>
#include <atomic>
#include <cmath>

namespace ayx
{
    namespace
    {
        constexpr float ln1000 = 6.907755f;             // -60 dB
        constexpr int tableSize = 512;
        constexpr float tableLo = 4.5f, tableOct = 10.f;   // log2 (Hz): 22.6 Hz .. 23 kHz

        struct Mode { float hz, q, gain; };

        // Korpus als Summe von Resonanzen (mit Phase, darum auch Täler) auf einem direkten Anteil
        class BodyTables
        {
        public:
            static const BodyTables& get() { static const BodyTables t; return t; }

            float at (int kind, int ch, float log2Hz) const noexcept
            {
                const float x = std::clamp ((log2Hz - tableLo) / tableOct, 0.f, 0.9999f) * static_cast<float> (tableSize);
                const int i = static_cast<int> (x);
                const auto& t = data[static_cast<size_t> (kind)][static_cast<size_t> (ch)];
                const float a = t[static_cast<size_t> (i)];
                return a + (t[static_cast<size_t> (i + 1)] - a) * (x - static_cast<float> (i));
            }

            // beide Seiten auf einmal
            void both (int kind, float log2Hz, float& l, float& r) const noexcept
            {
                const float x = std::clamp ((log2Hz - tableLo) / tableOct, 0.f, 0.9999f) * static_cast<float> (tableSize);
                const auto i = static_cast<size_t> (x);
                const float fr = x - static_cast<float> (i);
                const auto& tl = data[static_cast<size_t> (kind)][0];
                const auto& tr = data[static_cast<size_t> (kind)][1];
                l = tl[i] + (tl[i + 1] - tl[i]) * fr;
                r = tr[i] + (tr[i + 1] - tr[i]) * fr;
            }

            std::array<float, 64> bow {}, lips {};          // Pegel je Teilton, der nur von seiner Nummer abhängt

        private:
            BodyTables()
            {
                for (size_t i = 0; i < bow.size(); ++i)
                {
                    const float k = static_cast<float> (i + 1), b = std::sin (dsp::pi * 0.105f * k);          // Bogenstelle
                    bow[i] = std::sqrt (b * b + 0.06f) / k * 2.1f;
                    lips[i] = 0.72f / std::pow (k, 0.9f);
                }
                for (int kind = 0; kind < BodyEngine::NumKinds; ++kind)
                    for (int ch = 0; ch < 2; ++ch) build (kind, ch);
            }

            void build (int kind, int ch)
            {
                std::array<Mode, 64> modes {};
                int n = 0;
                auto add = [&] (float hz, float q, float g) { modes[static_cast<size_t> (n++)] = { hz, q, g }; };
                float direct = 0.3f, roll = 3000.f, rollPow = 2.f, low = 60.f;
                dsp::Rng fixed (0x1234567u + static_cast<std::uint32_t> (kind) * 977u);                 // gleich für links/rechts
                dsp::Rng side (0x7654321u + static_cast<std::uint32_t> (kind * 2 + ch) * 7919u);         // je Seite anders

                // dichte obere Holz-Resonanzen: gleiche Lage, links und rechts etwas anders abgestrahlt
                auto wood = [&] (float from, float to, int num, float q, float g)
                {
                    for (int i = 0; i < num; ++i)
                    {
                        const float u = (static_cast<float> (i) + 0.5f + 0.35f * fixed.bi()) / static_cast<float> (num);
                        const float sign = fixed.bi() > 0.f ? 1.f : -1.f;
                        add (from * std::pow (to / from, u), q, sign * g * (0.65f + 0.85f * side.bi()));
                    }
                };

                switch (kind)
                {
                    case BodyEngine::Nylon:
                        add (104.f, 9.f, 0.75f); add (201.f, 11.f, 0.85f); add (247.f, 12.f, -0.35f); add (394.f, 13.f, 0.5f);
                        wood (480.f, 7500.f, 28, 11.f, 0.30f);
                        direct = 0.42f; roll = 6800.f; rollPow = 1.6f; low = 70.f;
                        break;
                    case BodyEngine::Cello:
                        add (97.f, 8.f, 0.8f); add (176.f, 10.f, 0.95f); add (207.f, 11.f, 0.65f); add (296.f, 11.f, -0.45f);
                        wood (380.f, 1500.f, 14, 10.f, 0.42f);
                        wood (1600.f, 2700.f, 9, 8.f, 0.34f);                                             // Steg-Hügel
                        direct = 0.36f; roll = 3300.f; rollPow = 2.2f; low = 55.f;
                        break;
                    case BodyEngine::Reed:
                        add (300.f, 1.6f, 0.75f); add (1050.f, 2.6f, 1.25f); add (2300.f, 3.5f, 0.35f);
                        wood (300.f, 2600.f, 10, 6.f, 0.10f);
                        direct = 0.28f; roll = 4000.f; rollPow = 2.0f; low = 90.f;
                        break;
                    default: // Horn
                        add (330.f, 1.1f, 1.05f); add (640.f, 1.7f, 0.45f);
                        wood (250.f, 2400.f, 10, 5.f, 0.08f);
                        direct = 0.26f; roll = 1500.f; rollPow = 2.6f; low = 80.f;
                        break;
                }

                auto& t = data[static_cast<size_t> (kind)][static_cast<size_t> (ch)];
                for (int i = 0; i <= tableSize; ++i)
                {
                    const float f = std::exp2 (tableLo + tableOct * static_cast<float> (i) / static_cast<float> (tableSize));
                    float x = direct, y = 0.f;
                    for (int m = 0; m < n; ++m)
                    {
                        // Resonanz a / (1 + jQ (f/f0 - f0/f))
                        const auto& md = modes[static_cast<size_t> (m)];
                        const float d = md.q * (f / md.hz - md.hz / f);
                        const float den = 1.f / (1.f + d * d);
                        x += md.gain * den; y -= md.gain * d * den;
                    }
                    const float hp = 1.f / (1.f + (low / f) * (low / f));
                    const float lp = 1.f / (1.f + std::pow (f / roll, rollPow));
                    t[static_cast<size_t> (i)] = std::sqrt (x * x + y * y) * hp * lp;
                }
                // Gleichmäßig spielbar: Ausschläge um den geglätteten Verlauf (1 Oktave) stauchen, unten stärker als oben.
                // Sonst verschluckt ein Tal im Korpus einzelne Grundtöne.
                {
                    const auto raw = t;
                    const int half = tableSize / static_cast<int> (tableOct) / 2;
                    for (int i = 0; i <= tableSize; ++i)
                    {
                        float m = 0.f; int c = 0;
                        for (int j = std::max (0, i - half); j <= std::min (tableSize, i + half); ++j) { m += std::log (raw[static_cast<size_t> (j)] + 1.0e-6f); ++c; }
                        m /= static_cast<float> (c);
                        const float oct = tableLo + tableOct * static_cast<float> (i) / static_cast<float> (tableSize);
                        const float keep = 0.38f + 0.42f * dsp::smoothstep (9.2f, 10.8f, oct);                     // ~600 Hz .. 1.8 kHz
                        t[static_cast<size_t> (i)] = std::exp (m + keep * (std::log (raw[static_cast<size_t> (i)] + 1.0e-6f) - m));
                    }
                }
                // auf gleiche mittlere Stärke 120..1200 Hz bringen
                float s = 0.f; int c = 0;
                for (int i = 0; i <= tableSize; ++i)
                {
                    const float f = std::exp2 (tableLo + tableOct * static_cast<float> (i) / static_cast<float> (tableSize));
                    if (f > 120.f && f < 1200.f) { s += t[static_cast<size_t> (i)] * t[static_cast<size_t> (i)]; ++c; }
                }
                const float g = 1.f / std::sqrt (s / static_cast<float> (std::max (1, c)));
                for (auto& v : t) v *= g;
            }

            std::array<std::array<std::array<float, tableSize + 1>, 2>, BodyEngine::NumKinds> data {};
        };

        // Rohrblatt: ungerade Teiltöne tragen, die geraden füllen auf
        constexpr std::array<float, 8> reedShape { 1.f, 0.20f, 0.92f, 0.16f, 0.58f, 0.13f, 0.34f, 0.10f };
    }

    // Jede Instanz ist ein anderer "Spieler" (eigene Zufallsfolge). Ein Synth legt immer 32 Stück an (16 Stimmen x 2 Sounds):
    // darum modulo 32, dann klingt jede Plugin-Instanz gleich.
    BodyEngine::BodyEngine()
    {
        static std::atomic<std::uint32_t> counter { 0 };
        rng = dsp::Rng (0x51ab37d9u + (counter.fetch_add (1) % 32u) * 0x9e3779b1u);
        for (int i = 0; i < 8; ++i) (void) rng.nextU32();
        lean = 4.5f * rng.bi();
    }

    float BodyEngine::bodyGain (int k, int ch, float hz) noexcept
    {
        return BodyTables::get().at (std::clamp (k, 0, NumKinds - 1), std::clamp (ch, 0, 1), std::log2 (std::max (hz, 20.f)));
    }

    void BodyEngine::prepare (float sampleRate)
    {
        sr = sampleRate;
        (void) BodyTables::get();
        for (int i = 0; i < maxPartials; ++i) logK[static_cast<size_t> (i)] = std::log2 (static_cast<float> (i + 1));
        const float hz[3] = { 104.f, 201.f, 394.f }, t60[3] = { 0.22f, 0.16f, 0.09f };
        for (size_t i = 0; i < 3; ++i)
        {
            const float rad = std::exp (-ln1000 / (t60[i] * sr)), w = dsp::twoPi * hz[i] / sr;
            tCr[i] = rad * std::cos (w); tCi[i] = rad * std::sin (w);
        }
        nBurstCoef = std::exp (-1.f / (0.006f * sr));
        reset();
    }

    void BodyEngine::reset()
    {
        re.fill (1.f); im.fill (0.f);
        ampL.fill (0.f); ampR.fill (0.f); stepL.fill (0.f); stepR.fill (0.f);
        tRe.fill (0.f); tIm.fill (0.f);
        nLp1 = nLp2 = nHp = nGain = nBurst = 0.f;
        lastFreq = 0.f; press = 0.f; age = 0.f;
        held = false; quiet = true; fresh = true;
    }

    void BodyEngine::start (float freqHz, float velocity, const EngineParams& p, bool legato)
    {
        const int newKind = std::clamp (p.bodyKind, 0, NumKinds - 1);
        vel = dsp::clamp01 (velocity);
        held = true;
        if (legato && ! quiet && newKind == kind && kind != Nylon)
        {
            press *= 0.72f;             // Bogenwechsel / Zungenstoß: kurz nachgeben, der Ton läuft weiter
            return;
        }
        const bool ringing = legato && ! quiet;
        kind = newKind;
        quiet = false; fresh = true; mulDt = 0.f; ampLeft = 0;
        age = 0.f; press = 0.f;
        lastFreq = 0.f;
        const float life = dsp::clamp01 (p.bodyLife), f0 = std::max (freqHz, 8.f);

        for (size_t i = 0; i < maxPartials; ++i) { jit[i] = rng.bi(); jitTo[i] = rng.bi(); }
        wander = 0.f; wanderTo = rng.bi(); jitClock = 0.f;
        vibPhase = 0.f; vibRate = 5.2f + 0.35f * rng.bi();
        scoop = 1.f;

        if (! ringing)
        {
            ampL.fill (0.f); ampR.fill (0.f);
            dsp::Rng common (0x3c6ef372u);          // für alle Spieler gleich: gemeinsamer Einsatz löscht sich nicht aus
            for (size_t i = 0; i < maxPartials; ++i)
            {
                // Zupfen: alle Teiltöne starten im Nulldurchgang (kein Knack). Sonst: verteilte Phasen (weicher Scheitel)
                const float ph = kind == Nylon ? 0.f : dsp::twoPi * common.uni();
                re[i] = std::cos (ph); im[i] = std::sin (ph);
            }
        }

        if (kind == Nylon)
        {
            const float tone = dsp::clamp01 (p.bodyTone + p.velBright * 0.5f);
            pickPos = 0.27f - 0.14f * tone + 0.012f * rng.bi();
            const float finger = dsp::logMap (tone, 1000.f, 7500.f) * std::pow (std::max (1.f, f0 / 130.f), 0.35f);                        // Fingerkuppe: weich -> Nagel
            const float ring = dsp::logMap (life, 1.6f, 11.f) * std::pow (110.f / std::max (f0, 40.f), 0.34f);
            for (int i = 0; i < maxPartials; ++i)
            {
                const auto s = static_cast<size_t> (i);
                const float k = static_cast<float> (i + 1), f = f0 * k;
                const float comb = std::abs (std::sin (dsp::pi * k * pickPos)) + 0.05f;
                const float a = comb / std::pow (k, 1.05f) * std::exp (-f / finger) * (1.f + 0.12f * rng.bi());
                const float t = std::max (0.03f, ring / (1.f + std::pow (f / 1500.f, 1.25f)));
                pluckFast[s] = 0.62f * a; pluckSlow[s] = 0.38f * a;
                decFast[s] = ln1000 / (0.38f * t); decSlow[s] = ln1000 / t;
            }
            const float thump = (0.035f + 0.05f * vel) * (1.f - 0.4f * tone);
            tRe = { 0.f, 0.f, 0.f }; tIm = { 0.f, 0.f, 0.f };
            tRe[0] = thump; tRe[1] = -0.8f * thump; tRe[2] = 0.45f * thump;
            nBurst = (0.02f + 0.05f * tone) * vel;
        }
        else
        {
            tRe.fill (0.f); tIm.fill (0.f);
            nBurst = (kind == Cello ? 0.035f : 0.012f) * vel * life;                        // Bogen greift / Zunge
        }
    }

    void BodyEngine::setRotation (float f) noexcept
    {
        const float w = dsp::twoPi * f / sr;
        const float limit = 0.45f * sr;
        // weiches Blech und Rohrblatt haben oben nichts mehr zu sagen: weniger Teiltöne rechnen
        const int most = kind == Horn ? 32 : kind == Reed ? 48 : maxPartials;
        const int want = std::clamp (static_cast<int> (limit / f), 1, most);
        count = std::min (most, (want + 7) & ~7);
        // Winkel per Vielfach-Drehung statt 64 x sin/cos
        const float c1 = std::cos (w), s1 = std::sin (w);
        float c = 1.f, s = 0.f;
        for (int i = 0; i < maxPartials; ++i)
        {
            const float nc = c * c1 - s * s1, ns = c * s1 + s * c1;
            c = nc; s = ns;
            cr[static_cast<size_t> (i)] = i < want ? c : 1.f;
            ci[static_cast<size_t> (i)] = i < want ? s : 0.f;
        }
        lastFreq = f;
    }

    void BodyEngine::updateAmps (float f, float dt, const EngineParams& p, bool snap) noexcept
    {
        const auto& body = BodyTables::get();
        const float life = dsp::clamp01 (p.bodyLife);
        const float tone = dsp::clamp01 (p.bodyTone + p.velBright * 0.5f);
        const float lf = std::log2 (std::max (f, 20.f));
        const float limit = 0.45f * sr, fadeFrom = 0.40f * sr;

        // Druck von Bogen, Atem oder Lippen: baut sich auf, lässt nach dem Loslassen nach
        if (kind != Nylon)
        {
            const float tau = held ? (kind == Horn ? 0.055f : kind == Reed ? 0.032f : 0.045f) * (1.3f - 0.6f * vel) : 0.16f;
            press += ((held ? 1.f : 0.f) - press) * (1.f - std::exp (-dt / tau));
        }
        // Unruhe je Teilton: alle ~70 ms ein neues Ziel, weich angefahren
        jitClock += dt / 0.07f;
        if (jitClock >= 1.f) { jitClock -= 1.f; for (auto& j : jitTo) j = rng.bi(); }
        const float jk = 1.f - std::exp (-dt / 0.05f);

        const float cutoff = kind == Cello ? dsp::logMap (tone, 800.f, 5200.f) * (0.35f + 0.65f * press)
                           : kind == Reed  ? dsp::logMap (tone, 750.f, 4200.f) * (0.40f + 0.60f * press)
                                           : dsp::logMap (tone, 330.f, 2600.f) * (0.30f + 0.70f * press * press) * (0.75f + 0.5f * vel);
        const float over = kind == Horn ? 1.f + 0.18f * std::exp (-age / 0.12f) : 1.f;        // Blech: kleiner Anstoß
        const float inv = 1.f / std::max (cutoff, 100.f);
        const float relFast = held ? 0.f : ln1000 / 0.24f;                                     // Finger dämpft die Saite

        // hohe Lagen: weniger Teiltöne im Spiel, darum etwas anheben (gleichmäßige Lautheit über die Tastatur)
        const float high = kind == Nylon ? std::pow (std::clamp (f / 150.f, 1.f, 8.f), 0.55f) : std::pow (std::clamp (f / 420.f, 1.f, 4.f), kind == Horn ? 0.9f : 0.45f);
        const float g = 0.42f * (0.68f + 0.32f * vel) * high;
        if (kind == Nylon && (std::abs (dt - mulDt) > 1.0e-9f || held != mulHeld))
        {
            for (size_t i = 0; i < maxPartials; ++i) { mulFast[i] = std::exp (-(decFast[i] + relFast) * dt); mulSlow[i] = std::exp (-(decSlow[i] + relFast) * dt); }
            mulDt = dt;
        }
        float loud = 0.f;
        int top = 0;
        for (int i = 0; i < count; ++i)
        {
            const auto s = static_cast<size_t> (i);
            const float k = static_cast<float> (i + 1), fk = f * k;
            float a = 0.f;
            if (fk < limit)
            {
                if (kind == Nylon)
                {
                    pluckFast[s] *= mulFast[s]; pluckSlow[s] *= mulSlow[s];
                    a = pluckFast[s] + pluckSlow[s];
                    loud += a;
                    a *= 1.5f;
                }
                else
                {
                    const float x = fk * inv;
                    if (kind == Cello)
                        a = body.bow[s] / (1.f + x * x);
                    else if (kind == Reed)
                    {
                        const float sh = i < 8 ? reedShape[s] : 0.17f * 8.f / k * ((i & 1) != 0 ? 0.35f : 1.f);
                        a = sh * 0.62f / (1.f + x * x * x);
                    }
                    else
                        a = body.lips[s] * over / (1.f + x * x * x);
                    jit[s] += (jitTo[s] - jit[s]) * jk;
                    a *= press * (1.f + life * 0.22f * jit[s] * std::min (1.f, 0.4f + 0.1f * k));
                }
                if (fk > fadeFrom) a *= (limit - fk) / (limit - fadeFrom);
            }
            float tl = 0.f, tr = 0.f;
            if (a > 0.f) { body.both (kind, lf + logK[s], tl, tr); tl *= a * g; tr *= a * g; }
            if (snap) { ampL[s] = tl; ampR[s] = tr; }
            if (tl + tr + ampL[s] + ampR[s] > 8.0e-6f) top = i;                                // -102 dB: darüber hört und rechnet niemand
            stepL[s] = tl; stepR[s] = tr;                                                      // hier: Ziel (render macht daraus den Schritt)
        }
        active = std::min (count, (top + 8) & ~7);
        for (int i = active; i < maxPartials; ++i) { const auto s = static_cast<size_t> (i); ampL[s] = ampR[s] = stepL[s] = stepR[s] = 0.f; }

        if (kind == Nylon) { if (loud < 1.0e-5f && age > 0.05f) quiet = true; }
        else if (! held && press < 1.0e-4f) quiet = true;
        nGain = kind == Nylon ? 0.f : life * press * vel * (kind == Cello ? 0.0022f : kind == Reed ? 0.0015f : 0.0006f);
    }

    void BodyEngine::render (float* l, float* r, int n, float freqHz, const EngineParams& p) noexcept
    {
        if (quiet) { std::fill (l, l + n, 0.f); std::fill (r, r + n, 0.f); return; }

        const float dt = static_cast<float> (n) / sr;
        const float life = dsp::clamp01 (p.bodyLife);

        // Tonhöhe: Anschleifen, verzögertes Vibrato mit leicht wanderndem Tempo, kleine Unruhe
        float ct = 0.f;
        if (kind == Nylon) ct = 7.f * life * vel * std::exp (-age / 0.07f);                    // straffe Saite direkt nach dem Zupfen
        else
        {
            const float depth = kind == Cello ? 15.f : kind == Reed ? 17.f : 4.f;
            const float slide = kind == Cello ? 22.f : kind == Reed ? 45.f : 14.f;
            const float in = dsp::smoothstep (0.28f, 0.95f, age);
            vibPhase += dt * vibRate * (1.f + 0.05f * wander);
            vibPhase -= std::floor (vibPhase);
            wander += (wanderTo - wander) * (1.f - std::exp (-dt / 0.18f));
            if (std::abs (wanderTo - wander) < 0.08f) wanderTo = rng.bi();
            scoop *= std::exp (-dt / 0.045f);
            ct = life * (depth * in * std::sin (dsp::twoPi * vibPhase) + 2.5f * wander + lean - slide * scoop);
        }
        const float f = std::max (8.f, freqHz) * std::exp2 (ct / 1200.f);
        if (lastFreq <= 0.f || std::abs (f - lastFreq) > lastFreq * 1.0e-6f) setRotation (f);

        // Pegel der Teiltöne nur jeden zweiten Abschnitt neu (ca. alle 1.3 ms), dazwischen läuft die Rampe weiter
        const bool newAmps = ampLeft < n || fresh || held != mulHeld;
        const int span = 2 * n;
        if (newAmps) { updateAmps (f, static_cast<float> (span) / sr, p, fresh && kind == Nylon); ampLeft = span; mulHeld = held; }
        fresh = false;
        age += dt;
        ampLeft -= n;

        const float invN = 1.f / static_cast<float> (span);
        for (int i = 0; i < active; ++i)
        {
            const auto s = static_cast<size_t> (i);
            if (newAmps) { stepL[s] = (stepL[s] - ampL[s]) * invN; stepR[s] = (stepR[s] - ampR[s]) * invN; }
            const float m = 1.5f - 0.5f * (re[s] * re[s] + im[s] * im[s]);                     // Betrag der Zeiger bei 1 halten
            re[s] *= m; im[s] *= m;
        }

        const float lpC = 1.f - std::exp (-dsp::twoPi * (kind == Cello ? 2600.f : kind == Nylon ? 3200.f : 1900.f) / sr);
        const float hpC = 1.f - std::exp (-dsp::twoPi * (kind == Cello ? 700.f : 500.f) / sr);
        // Rechenbahnen zu je 8 Teiltönen auf lokalen Kopien: so kann der Compiler sie gemeinsam (SIMD) rechnen
        constexpr int W = 8;
        alignas (32) std::array<float, 64 * W> laneL {}, laneR {};
        const int len = std::min (n, 64);
        for (int b = 0; b < active; b += W)
        {
            alignas (32) float zr[W], zi[W], cc[W], ss[W], al[W], ar[W], dl[W], dr[W];
            for (int j = 0; j < W; ++j)
            {
                const auto s = static_cast<size_t> (b + j);
                zr[j] = re[s]; zi[j] = im[s]; cc[j] = cr[s]; ss[j] = ci[s];
                al[j] = ampL[s]; ar[j] = ampR[s]; dl[j] = stepL[s]; dr[j] = stepR[s];
            }
            for (int i = 0; i < len; ++i)
            {
                float* oL = laneL.data() + i * W;
                float* oR = laneR.data() + i * W;
                for (int j = 0; j < W; ++j)
                {
                    const float nr = zr[j] * cc[j] - zi[j] * ss[j];
                    const float ni = zr[j] * ss[j] + zi[j] * cc[j];
                    zr[j] = nr; zi[j] = ni;
                    al[j] += dl[j]; ar[j] += dr[j];
                    oL[j] += ni * al[j]; oR[j] += ni * ar[j];
                }
            }
            for (int j = 0; j < W; ++j)
            {
                const auto s = static_cast<size_t> (b + j);
                re[s] = zr[j]; im[s] = zi[j]; ampL[s] = al[j]; ampR[s] = ar[j];
            }
        }
        for (int i = 0; i < n; ++i)
        {
            const float* oL = laneL.data() + i * W;
            const float* oR = laneR.data() + i * W;
            float a = 0.f, c = 0.f;
            for (int j = 0; j < W; ++j) { a += oL[j]; c += oR[j]; }
            nLp1 += (rng.bi() - nLp1) * lpC;
            nLp2 += (nLp1 - nLp2) * lpC;
            nHp += (nLp2 - nHp) * hpC;
            float extra = (nLp2 - nHp) * (nGain * 6.f + nBurst * 3.f);
            nBurst *= nBurstCoef;
            if (kind == Nylon)
                for (size_t t = 0; t < 3; ++t)
                {
                    const float nr = tRe[t] * tCr[t] - tIm[t] * tCi[t];
                    const float ni = tRe[t] * tCi[t] + tIm[t] * tCr[t];
                    tRe[t] = nr; tIm[t] = ni;
                    extra += ni;
                }
            l[i] = a + extra;
            r[i] = c + extra;
        }
    }
}
