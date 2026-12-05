// Klangqualität aller Werkspresets: Regeln, nach denen professionelle Sounddesigner Presets prüfen
// (siehe Docs/SOUNDDESIGN.md). Gemessen wird, nicht gehört:
//   - Bass mono: unter 150 Hz fast kein Seitensignal (sonst wird der Bass in Mono/auf Clubanlagen dünn)
//   - keine stechende Resonanz zwischen 1.5 und 8 kHz (schmale Spitze über ihren Nachbarbändern)
//   - Flächen und Leads bewegen sich beim Halten (statische Klänge wirken billig)
//   - Spitzenpegel inkl. Zwischenwerten (True Peak) unter 0 dBFS, kein Gleichanteil
//   - spielbar über die Tastatur: tiefe, mittlere und hohe Töne alle hörbar und im Gleichgewicht
//   - ausdrucksstark: Anschlag ändert Lautstärke oder Helligkeit, das Modulationsrad ändert hörbar den Klang
//   - nicht dumpf: genug Energie über 1 kHz (sonst klingt es wie durch eine Decke)
//   - mono-tauglich: in Mono kein großer Pegelverlust durch Phasen-Auslöschung
//   - auf dem Handy hörbar: durch einen Hochpass bei 300 Hz (kleine Lautsprecher) bleibt genug übrig
#include "TestUtil.h"

namespace test
{
    namespace
    {
        using namespace ayx;
        using namespace ayx::params;
        constexpr double QSR = 48000.0;

        // Leistungsspektrum eines beliebigen Signals (Hann), Länge = Zweierpotenz <= len
        std::vector<double> spectrumOf (const std::vector<float>& x, int start, int len, int& n)
        {
            int order = 1;
            while ((1 << (order + 1)) <= len && order < 17) ++order;
            n = 1 << order;
            juce::dsp::FFT fft (order);
            std::vector<float> d (static_cast<size_t> (n * 2), 0.f);
            for (int i = 0; i < n; ++i)
            {
                const float w = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * static_cast<float> (i) / static_cast<float> (n));
                d[static_cast<size_t> (i)] = x[static_cast<size_t> (start + i)] * w;
            }
            fft.performFrequencyOnlyForwardTransform (d.data());
            std::vector<double> p (static_cast<size_t> (n / 2));
            for (size_t i = 0; i < p.size(); ++i) p[i] = static_cast<double> (d[i]) * d[i];
            return p;
        }

        double bandEnergy (const std::vector<double>& p, int n, double lo, double hi)
        {
            double e = 0.0;
            const double bin = QSR / n;
            for (int i = std::max (1, static_cast<int> (lo / bin)); i <= std::min (static_cast<int> (p.size()) - 1, static_cast<int> (hi / bin)); ++i) e += p[static_cast<size_t> (i)];
            return e;
        }

        // Helligkeit: Anteil der Energie über 1 kHz (dB). Der Schwerpunkt (Centroid) taugt dafür nicht -
        // bei weichen Klängen sitzt er immer auf dem Grundton, egal wie hell die Obertöne sind.
        double brightness (const std::vector<double>& p, int n)
        {
            return 10.0 * std::log10 ((bandEnergy (p, n, 1000.0, 20000.0) + 1e-20) / (bandEnergy (p, n, 40.0, 20000.0) + 1e-20));
        }

        std::vector<float> midOf (const juce::AudioBuffer<float>& b)
        {
            std::vector<float> m (static_cast<size_t> (b.getNumSamples()));
            for (int i = 0; i < b.getNumSamples(); ++i) m[static_cast<size_t> (i)] = 0.5f * (b.getSample (0, i) + b.getSample (1, i));
            return m;
        }

        std::vector<float> sideOf (const juce::AudioBuffer<float>& b)
        {
            std::vector<float> s (static_cast<size_t> (b.getNumSamples()));
            for (int i = 0; i < b.getNumSamples(); ++i) s[static_cast<size_t> (i)] = 0.5f * (b.getSample (0, i) - b.getSample (1, i));
            return s;
        }

        // Spitzenpegel mit Zwischenwerten: 4-fach überabgetastet (FIR, linearphasig)
        float truePeak (const juce::AudioBuffer<float>& b)
        {
            juce::dsp::Oversampling<float> os (2, 2, juce::dsp::Oversampling<float>::filterHalfBandFIREquiripple, true, false);
            const int block = 512;
            os.initProcessing (static_cast<size_t> (block));
            juce::AudioBuffer<float> tmp (2, block);
            float pk = 0.f;
            for (int pos = 0; pos < b.getNumSamples(); pos += block)
            {
                const int len = std::min (block, b.getNumSamples() - pos);
                tmp.clear();
                for (int c = 0; c < 2; ++c) tmp.copyFrom (c, 0, b, c, pos, len);
                juce::dsp::AudioBlock<float> blk (tmp);
                auto up = os.processSamplesUp (blk);
                for (size_t c = 0; c < up.getNumChannels(); ++c)
                    for (size_t i = 0; i < up.getNumSamples(); ++i) pk = std::max (pk, std::abs (up.getSample (static_cast<int> (c), static_cast<int> (i))));
                os.processSamplesDown (blk);
            }
            return pk;
        }

        // Handy-Lautsprecher: Hochpass 24 dB/Okt. bei 300 Hz (kleine Lautsprecher geben darunter fast nichts wieder).
        // Ergebnis: Pegel durch den "Handy" relativ zum vollen Pegel, in dB
        float phoneDb (const std::vector<float>& x, int start, int len)
        {
            const float g = std::tan (juce::MathConstants<float>::pi * 300.f / static_cast<float> (QSR));
            const float ks[2] = { 1.f / 0.5412f, 1.f / 1.3066f };
            float ic1[2] = { 0.f, 0.f }, ic2[2] = { 0.f, 0.f };
            double eFull = 0.0, eHp = 0.0;
            for (int i = 0; i < start + len; ++i)
            {
                float y = x[static_cast<size_t> (i)];
                for (int st = 0; st < 2; ++st)
                {
                    const float a1 = 1.f / (1.f + g * (g + ks[st])), a2 = g * a1, a3 = g * a2;
                    const float v3 = y - ic2[st], v1 = a1 * ic1[st] + a2 * v3, v2 = ic2[st] + a2 * ic1[st] + a3 * v3;
                    ic1[st] = 2.f * v1 - ic1[st]; ic2[st] = 2.f * v2 - ic2[st];
                    y = y - ks[st] * v1 - v2;
                }
                if (i >= start) { eFull += static_cast<double> (x[static_cast<size_t> (i)]) * x[static_cast<size_t> (i)]; eHp += static_cast<double> (y) * y; }
            }
            return static_cast<float> (10.0 * std::log10 ((eHp + 1e-20) / (eFull + 1e-20)));
        }

        struct Quality
        {
            juce::String name, category;
            float lowSideDb = 0.f;       // Seitensignal unter 110 Hz relativ zur Mitte
            float lowShareDb = 0.f;      // Anteil unter 110 Hz an allem (Leads: kaum Tiefen -> Prüfung ohne Bedeutung)
            float monoDb = 0.f;          // Pegel in Mono gegen Stereo (Phasen-Auslöschung)
            float phone = 0.f;           // Pegel durch einen Handy-Lautsprecher gegen voll
            float harshDb = 0.f;         // stärkste schmale Spitze 1.5-8 kHz über den Nachbarbändern
            float harshHz = 0.f;
            float motionDb = 0.f;        // Bewegung beim Halten (Streuung der Bandpegel, ohne Verlauf)
            float truePeakDb = 0.f;
            float dc = 0.f;
            float lowDb = 0.f, midDb = 0.f, highDb = 0.f;     // Töne 36 / 60 / 84
            float velDb = 0.f, velBright = 0.f;               // fest gegen leise angeschlagen (Pegel, Helligkeit in dB)
            float wheelBright = 0.f, wheelDb = 0.f;           // Modulationsrad ganz auf
            float wheelSpec = 0.f;                            // mittlere Änderung der Terzband-Pegel (ohne Gesamtpegel)
            float dullDb = 0.f;                               // Anteil über 1 kHz im Akkord (Grundeinstellung)
        };

        using Setup = std::function<void (Proc&)>;

        juce::AudioBuffer<float> play (const Setup& setup, const std::vector<Ev>& ev, double seconds, int wheel = -1)
        {
            auto p = makeProc (QSR, 512);
            setup (*p);
            auto events = ev;
            if (wheel >= 0) events.push_back (cc (QSR, 0.0, 1, wheel));
            return render (*p, events, QSR, seconds, 512);
        }

        bool heldCategory (const juce::String& c) { return c == "Pads" || c == "Leads"; }

        Quality measure (const Setup& i, const juce::String& name, const juce::String& category)
        {
            Quality q;
            q.name = name; q.category = category;
            const bool slow = slowCategory (category);
            const double t0 = slow ? 1.2 : 0.3;

            // gehaltener Akkord mit Bass
            const std::vector<Ev> chord { on (QSR, 0.0, 36, 0.8f), on (QSR, 0.0, 48, 0.8f), on (QSR, 0.0, 55, 0.8f), on (QSR, 0.0, 63, 0.8f), on (QSR, 0.0, 70, 0.8f),
                                          off (QSR, 4.0, 36), off (QSR, 4.0, 48), off (QSR, 4.0, 55), off (QSR, 4.0, 63), off (QSR, 4.0, 70) };
            const auto b = play (i, chord, 5.0);
            const auto mid = midOf (b), side = sideOf (b);
            const int start = static_cast<int> (t0 * QSR), len = static_cast<int> (2.6 * QSR);
            int n = 0;
            const auto pm = spectrumOf (mid, start, len, n);
            const auto ps = spectrumOf (side, start, len, n);
            q.lowSideDb = static_cast<float> (10.0 * std::log10 ((bandEnergy (ps, n, 20.0, 110.0) + 1e-20) / (bandEnergy (pm, n, 20.0, 110.0) + 1e-20)));
            q.lowShareDb = static_cast<float> (10.0 * std::log10 ((bandEnergy (pm, n, 20.0, 110.0) + bandEnergy (ps, n, 20.0, 110.0) + 1e-20)
                                                                  / (bandEnergy (pm, n, 20.0, 20000.0) + bandEnergy (ps, n, 20.0, 20000.0) + 1e-20)));

            // stechende Spitzen: 1/12-Oktav-Bänder gegen die umliegende Oktave.
            // Der Akkord wird in sechs Lagen (Ganztonschritte) gespielt und die Spektren gemittelt: Obertöne der Noten wandern mit,
            // eine feste Resonanz (Filter, Formant, Glocken-Teilton in fester Lage) bleibt stehen.
            {
                auto avg = pm;
                for (int tr : { 2, 4, 6, 8, 10 })
                {
                    std::vector<Ev> c2;
                    for (int nt : { 36, 48, 55, 63, 70 }) { c2.push_back (on (QSR, 0.0, nt + tr, 0.8f)); c2.push_back (off (QSR, 4.0, nt + tr)); }
                    const auto bt = play (i, c2, 4.2);
                    int nn = 0;
                    const auto pt = spectrumOf (midOf (bt), start, len, nn);
                    for (size_t k = 0; k < avg.size(); ++k) avg[k] += pt[k];
                }
                // 1/12-Oktav-Bänder gegen die mittlere Leistung der umliegenden Oktave (ohne das Band selbst)
                std::vector<double> f, e;
                for (double lo = 100.0; lo < 14000.0; lo *= std::pow (2.0, 1.0 / 12.0))
                {
                    f.push_back (lo * std::pow (2.0, 1.0 / 24.0));
                    e.push_back (bandEnergy (avg, n, lo, lo * std::pow (2.0, 1.0 / 12.0)) + 1e-20);
                }
                for (size_t k = 6; k + 6 < e.size(); ++k)
                {
                    if (f[k] < 1500.0 || f[k] > 8000.0) continue;
                    double nb = 0.0;
                    for (size_t j = k - 6; j <= k + 6; ++j) if (j != k) nb += e[j];
                    const double ex = 10.0 * std::log10 (e[k] / (nb / 12.0));
                    if (ex > q.harshDb) { q.harshDb = static_cast<float> (ex); q.harshHz = static_cast<float> (f[k]); }
                }
            }

            // Bewegung: ein gehaltener Ton (ein Akkord schwebt immer, das wäre keine Klang-Bewegung).
            // Bandpegel (1/3 Oktave, Mitte und Seite) alle 43 ms; Verlauf (Ein-/Ausklingen) per Gerade entfernt, dann Streuung
            {
                const auto one = play (i, { on (QSR, 0.0, 57, 0.8f), off (QSR, 8.0, 57) }, 8.0);
                const auto mid1 = midOf (one), side1 = sideOf (one);
                const int hop = 2048;
                const double tA = 2.0;          // nach dem Einschwingen; 5.5 s Fenster, damit auch langsame Drift (0.3 Hz) zählt
                std::vector<std::vector<double>> frames;
                for (int s = static_cast<int> (tA * QSR); s + hop * 2 < static_cast<int> (7.9 * QSR); s += hop)
                {
                    int m = 0;
                    const auto p = spectrumOf (mid1, s, hop * 2, m);
                    const auto pS = spectrumOf (side1, s, hop * 2, m);
                    std::vector<double> row;
                    for (double lo = 150.0; lo < 8000.0; lo *= std::pow (2.0, 1.0 / 3.0))
                    {
                        row.push_back (10.0 * std::log10 (bandEnergy (p, m, lo, lo * std::pow (2.0, 1.0 / 3.0)) + 1e-14));
                        row.push_back (10.0 * std::log10 (bandEnergy (pS, m, lo, lo * std::pow (2.0, 1.0 / 3.0)) + 1e-14));
                    }
                    frames.push_back (row);
                }
                double acc = 0.0; int cnt = 0;
                const size_t T = frames.size();
                double loudest = -300.0;
                for (const auto& row : frames) for (double y : row) loudest = std::max (loudest, y);
                for (size_t bnd = 0; bnd < frames[0].size(); ++bnd)
                {
                    double sx = 0, sy = 0, sxx = 0, sxy = 0, ymax = -300;
                    for (size_t t = 0; t < T; ++t) { const double y = frames[t][bnd]; sx += t; sy += y; sxx += static_cast<double> (t) * t; sxy += t * y; ymax = std::max (ymax, y); }
                    if (ymax < loudest - 30.0) continue;     // Band ohne nennenswerten Inhalt (nur Fensterreste)
                    const double slope = (T * sxy - sx * sy) / std::max (1e-9, T * sxx - sx * sx), icpt = (sy - slope * sx) / T;
                    double v = 0.0;
                    for (size_t t = 0; t < T; ++t) { const double r = frames[t][bnd] - (icpt + slope * t); v += r * r; }
                    acc += std::sqrt (v / T); ++cnt;
                }
                q.motionDb = static_cast<float> (acc / std::max (1, cnt));
            }

            float dcl = 0.f, dcr = 0.f;
            for (int k = 0; k < b.getNumSamples(); ++k) { dcl += b.getSample (0, k); dcr += b.getSample (1, k); }
            q.dc = std::max (std::abs (dcl), std::abs (dcr)) / static_cast<float> (b.getNumSamples());

            // Mono-Tauglichkeit: (L+R)/2 gegen den mittleren Pegel der Seiten. Gleich = 0 dB, unkorreliert = -3 dB,
            // gegenphasig (Haas, harte Unison-Breite) deutlich darunter
            {
                double em = 0.0, es = 0.0;
                for (int k = start; k < start + len; ++k)
                {
                    const double l = b.getSample (0, k), r = b.getSample (1, k);
                    em += 0.25 * (l + r) * (l + r); es += 0.5 * (l * l + r * r);
                }
                q.monoDb = static_cast<float> (10.0 * std::log10 ((em + 1e-20) / (es + 1e-20)));
            }

            // Handy: Bässe spielen eine Basslinie (A1-G2), Leads eine Melodie, alle anderen den Akkord
            if (category == "Bass")
            {
                std::vector<Ev> line;
                const int notes[] = { 33, 36, 40, 43, 36, 31 };
                for (int k = 0; k < 6; ++k) { line.push_back (on (QSR, 0.5 * k, notes[k], 0.85f)); line.push_back (off (QSR, 0.5 * k + 0.42, notes[k])); }
                const auto bl = play (i, line, 3.2);
                const auto ml = midOf (bl);
                q.phone = phoneDb (ml, static_cast<int> (0.02 * QSR), static_cast<int> (3.0 * QSR));
            }
            else if (category == "Leads")
            {
                // Leads spielen eine Melodie (eine Stimme), keinen tiefen Akkord
                std::vector<Ev> mel;
                const int notes[] = { 60, 63, 67, 70, 67, 72 };
                for (int k = 0; k < 6; ++k) { mel.push_back (on (QSR, 0.5 * k, notes[k], 0.8f)); mel.push_back (off (QSR, 0.5 * k + 0.45, notes[k])); }
                const auto bm = play (i, mel, 3.2);
                q.phone = phoneDb (midOf (bm), static_cast<int> (0.02 * QSR), static_cast<int> (3.0 * QSR));
                // Bass mono auch an der Melodie messen: ein MONO-Lead spielt im Akkord sonst den tiefsten Ton (C2),
                // den er in echt nie spielt
                int nn = 0;
                const auto pmL = spectrumOf (midOf (bm), static_cast<int> (0.02 * QSR), static_cast<int> (3.0 * QSR), nn);
                const auto psL = spectrumOf (sideOf (bm), static_cast<int> (0.02 * QSR), static_cast<int> (3.0 * QSR), nn);
                q.lowSideDb = static_cast<float> (10.0 * std::log10 ((bandEnergy (psL, nn, 20.0, 110.0) + 1e-20) / (bandEnergy (pmL, nn, 20.0, 110.0) + 1e-20)));
                q.lowShareDb = static_cast<float> (10.0 * std::log10 ((bandEnergy (pmL, nn, 20.0, 110.0) + bandEnergy (psL, nn, 20.0, 110.0) + 1e-20)
                                                                      / (bandEnergy (pmL, nn, 20.0, 20000.0) + bandEnergy (psL, nn, 20.0, 20000.0) + 1e-20)));
            }
            else
                q.phone = phoneDb (mid, start, len);

            // fester Anschlag, voller Akkord: True Peak
            {
                std::vector<Ev> hard;
                for (int nt : { 36, 48, 55, 63, 70, 79 }) { hard.push_back (on (QSR, 0.0, nt, 1.f)); hard.push_back (off (QSR, 2.5, nt)); }
                q.truePeakDb = dB (truePeak (play (i, hard, 3.5)));
            }

            // Lagen: tief, mitte, hoch
            auto levelOf = [&] (int note, float vel, double* bright)
            {
                const auto r = play (i, { on (QSR, 0.0, note, vel), off (QSR, slow ? 3.0 : 1.5, note) }, slow ? 3.2 : 1.7);
                const int s0 = static_cast<int> ((slow ? 1.0 : 0.02) * QSR);
                if (bright != nullptr) { int m = 0; const auto mm = midOf (r); const auto sp = spectrumOf (mm, s0, static_cast<int> ((slow ? 1.5 : 1.0) * QSR), m); *bright = brightness (sp, m); }
                return dB (rms (r, s0, static_cast<int> ((slow ? 1.5 : 1.0) * QSR)));
            };
            q.lowDb = levelOf (36, 0.8f, nullptr);
            q.midDb = levelOf (60, 0.8f, nullptr);
            q.highDb = levelOf (84, 0.8f, nullptr);
            double bSoft = 0, bHard = 0;
            const float soft = levelOf (60, 0.25f, &bSoft), hardL = levelOf (60, 1.f, &bHard);
            q.velDb = hardL - soft;
            q.velBright = static_cast<float> (bHard - bSoft);

            // Modulationsrad
            {
                const std::vector<Ev> ch2 { on (QSR, 0.05, 48, 0.8f), on (QSR, 0.05, 55, 0.8f), on (QSR, 0.05, 63, 0.8f), off (QSR, 3.0, 48), off (QSR, 3.0, 55), off (QSR, 3.0, 63) };
                const auto w0 = play (i, ch2, 3.2, 0), w1 = play (i, ch2, 3.2, 127);
                const int s0 = static_cast<int> ((slow ? 1.4 : 0.2) * QSR), l0 = static_cast<int> (1.4 * QSR);
                int m = 0;
                const auto m0 = midOf (w0), m1 = midOf (w1);
                const auto sp0 = spectrumOf (m0, s0, l0, m);
                const auto sp1 = spectrumOf (m1, s0, l0, m);
                const double c0 = brightness (sp0, m), c1 = brightness (sp1, m);
                q.dullDb = static_cast<float> (c0);
                q.wheelBright = static_cast<float> (c1 - c0);
                q.wheelDb = dB (rms (w1, s0, l0)) - dB (rms (w0, s0, l0));
                // Klangfarben-Änderung: ein Filter-Sweep mit Resonanz verschiebt Energie innerhalb der Höhen,
                // ohne den Anteil über 1 kHz zu ändern - hörbar ist er trotzdem
                {
                    std::vector<double> a0, a1;
                    for (double lo = 200.0; lo < 8000.0; lo *= std::pow (2.0, 1.0 / 3.0))
                    {
                        a0.push_back (10.0 * std::log10 (bandEnergy (sp0, m, lo, lo * std::pow (2.0, 1.0 / 3.0)) + 1e-20));
                        a1.push_back (10.0 * std::log10 (bandEnergy (sp1, m, lo, lo * std::pow (2.0, 1.0 / 3.0)) + 1e-20));
                    }
                    const double top = std::max (*std::max_element (a0.begin(), a0.end()), *std::max_element (a1.begin(), a1.end()));
                    double off = 0.0; int cnt = 0;
                    for (size_t k = 0; k < a0.size(); ++k) if (std::max (a0[k], a1[k]) > top - 40.0) { off += a1[k] - a0[k]; ++cnt; }
                    off /= std::max (1, cnt);
                    double acc = 0.0;
                    for (size_t k = 0; k < a0.size(); ++k) if (std::max (a0[k], a1[k]) > top - 40.0) acc += std::abs (a1[k] - a0[k] - off);
                    q.wheelSpec = static_cast<float> (acc / std::max (1, cnt));
                }
            }
            return q;
        }

        // Grenzen (Begründung in Docs/SOUNDDESIGN.md)
        constexpr float maxLowSideDb = -18.f;
        constexpr float maxHarshDb = 7.5f;
        constexpr float minMotionDb = 0.4f;
        constexpr float maxTruePeakDb = 0.f;
        constexpr float maxDc = 0.002f;
        constexpr float maxRegisterGapDb = 15.f;
        constexpr float minVelDb = 2.f, minVelBright = 2.f;
        constexpr float minWheelBright = 2.f, minWheelDb = 1.5f, minWheelSpec = 3.f;
        constexpr float minBrightDb = -48.f;
        constexpr float minMonoDb = -4.f;
        constexpr float minPhoneDb = -20.f;

        void checkAll (Ctx& ctx, const Quality& q)
        {
            const juce::String nm = q.name + ": ";
            ctx.check (q.lowSideDb < maxLowSideDb || q.lowShareDb < -40.f, nm + "Bass mono - Seitensignal unter 110 Hz " + juce::String (q.lowSideDb, 1) + " dB zur Mitte"
                       + (q.lowShareDb < -40.f ? " (kaum Tiefen: " + juce::String (q.lowShareDb, 1) + " dB)" : juce::String()));
            ctx.check (q.harshDb < maxHarshDb, nm + "keine stechende Resonanz - staerkste schmale Spitze " + juce::String (q.harshDb, 1) + " dB bei " + juce::String (q.harshHz, 0) + " Hz");
            if (heldCategory (q.category))
                ctx.check (q.motionDb > minMotionDb, nm + "bewegt sich beim Halten - " + juce::String (q.motionDb, 2) + " dB Streuung");
            ctx.check (q.truePeakDb < maxTruePeakDb, nm + "True Peak bei vollem Anschlag " + juce::String (q.truePeakDb, 2) + " dBFS");
            ctx.check (q.dc < maxDc, nm + "kein Gleichanteil (" + juce::String (q.dc, 5) + ")");
            ctx.check (q.lowDb > -60.f && q.highDb > -60.f && std::abs (q.lowDb - q.midDb) < maxRegisterGapDb && std::abs (q.highDb - q.midDb) < maxRegisterGapDb,
                       nm + "spielbar ueber die Tastatur - tief " + juce::String (q.lowDb, 1) + " / mitte " + juce::String (q.midDb, 1) + " / hoch " + juce::String (q.highDb, 1) + " dBFS");
            ctx.check (q.velDb > minVelDb || q.velBright > minVelBright,
                       nm + "Anschlag wirkt - fest gegen leise " + juce::String (q.velDb, 1) + " dB, Hoehen " + juce::String (q.velBright, 1) + " dB");
            ctx.check (q.wheelBright > minWheelBright || std::abs (q.wheelDb) > minWheelDb || q.wheelSpec > minWheelSpec,
                       nm + "Modulationsrad wirkt - Hoehen " + juce::String (q.wheelBright, 1) + " dB, Pegel " + juce::String (q.wheelDb, 1) + " dB, Klangfarbe "
                       + juce::String (q.wheelSpec, 1) + " dB");
            ctx.check (q.dullDb > minBrightDb, nm + "nicht dumpf - Anteil ueber 1 kHz " + juce::String (q.dullDb, 1) + " dB");
            ctx.check (q.monoDb > minMonoDb, nm + "mono-tauglich - Pegel in Mono " + juce::String (q.monoDb, 1) + " dB");
            ctx.check (q.phone > minPhoneDb, nm + "auf dem Handy hoerbar - Pegel durch 300-Hz-Hochpass " + juce::String (q.phone, 1) + " dB");
        }
    }

    void qualityTests (Ctx& ctx, const juce::File& report)
    {
        ctx.begin ("Klangqualitaet aller Presets (Bass mono, Resonanzen, Bewegung, Spitzen, Lagen, Anschlag, Modulationsrad)");
        juce::String txt;
        txt << "Preset                 | Bass-Seite | Spitze 1.5-8k     | Bewegung | True Peak | tief/mitte/hoch     | Anschlag dB/Hoehen | Mod-Rad Hoehen/dB | ueber 1k | Mono  | Handy\n";
        // Gegenproben: die Messungen unterscheiden wirklich (sonst wären die Grenzen wertlos)
        {
            auto base = [] (Proc& p)
            {
                set (p, AEngine, 2.f); set (p, BOn, 0.f); set (p, APadMorph, 50.f); set (p, APadUnison, 0.f);
                set (p, AAttack, 5.f); set (p, ASustain, 100.f); set (p, ACutoff, 3000.f); set (p, AReso, 10.f); set (p, AFenvAmt, 0.f);
                for (int x : { TapeOn, ChoOn, DlyOn, RevOn, WobOn }) set (p, x, 0.f);
                set (p, DriftPitch, 0.f); set (p, DriftCutoff, 0.f); set (p, DriftPan, 0.f);
                set (p, Motion, 0.f); set (p, Grit, 0.f); set (p, Space, 0.f);
            };
            const auto still = measure (base, "statisch", "Pads");
            ctx.check (still.motionDb < minMotionDb, "Gegenprobe: ein starrer Klang (eine Saege, ohne Drift/Chorus/Hall) misst " + juce::String (still.motionDb, 2) + " dB Bewegung - unter der Grenze");
            const auto alive = measure ([base] (Proc& p) { base (p); set (p, Motion, 50.f); set (p, ChoOn, 1.f); set (p, ChoMix, 40.f); set (p, DriftCutoff, 30.f); set (p, DriftPitch, 6.f); }, "lebendig", "Pads");
            ctx.check (alive.motionDb > minMotionDb, "Gegenprobe: derselbe Klang mit Chorus und Drift misst " + juce::String (alive.motionDb, 2) + " dB Bewegung - ueber der Grenze");
            const auto sharp = measure ([base] (Proc& p) { base (p); set (p, AReso, 92.f); set (p, ACutoff, 3000.f); set (p, AKeytrack, 0.f); }, "resonant", "Pads");
            ctx.check (sharp.harshDb > maxHarshDb, "Gegenprobe: Filter-Resonanz 92 % bei 3 kHz misst " + juce::String (sharp.harshDb, 1) + " dB Spitze bei " + juce::String (juce::roundToInt (sharp.harshHz)) + " Hz - ueber der Grenze");
        }

        const int count = static_cast<int> (PresetLibrary::factory().size());
        for (int i = 0; i < count; ++i)
        {
            const auto& pr = PresetLibrary::factory()[static_cast<size_t> (i)];
            const auto q = measure ([i] (Proc& p) { p.applyFactoryPreset (i); }, pr.name, pr.category);
            checkAll (ctx, q);
            txt << q.name.paddedRight (' ', 22) << " | " << juce::String (q.lowSideDb, 1).paddedLeft (' ', 7) << " dB | "
                << juce::String (q.harshDb, 1).paddedLeft (' ', 5) << " dB @" << juce::String (juce::roundToInt (q.harshHz)).paddedLeft (' ', 5) << " | "
                << juce::String (q.motionDb, 2).paddedLeft (' ', 5) << " dB | " << juce::String (q.truePeakDb, 2).paddedLeft (' ', 6) << " dB | "
                << (juce::String (juce::roundToInt (q.lowDb)) + " / " + juce::String (juce::roundToInt (q.midDb)) + " / " + juce::String (juce::roundToInt (q.highDb)) + " dBFS").paddedRight (' ', 19) << " | "
                << juce::String (q.velDb, 1).paddedLeft (' ', 4) << " dB " << juce::String (q.velBright, 1).paddedLeft (' ', 5) << " | " << juce::String (q.wheelBright, 1).paddedLeft (' ', 5) << " " << juce::String (q.wheelDb, 1).paddedLeft (' ', 5) << " | " << juce::String (q.dullDb, 1).paddedLeft (' ', 5) << " | " << juce::String (q.monoDb, 1).paddedLeft (' ', 5) << " | " << juce::String (q.phone, 1).paddedLeft (' ', 5) << "\n";
        }
        if (report != juce::File()) report.replaceWithText (txt);
        if (ctx.verbose || report != juce::File()) std::printf ("%s", txt.toRawUTF8());
    }
}
