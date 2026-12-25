// Ähnlichkeit der Werkspresets: kein Preset darf wie ein anderes klingen -
// auch nicht, wenn man an den Hauptreglern ein Stück dreht (XY-Feld, GRIT, MOTION, BLEND, die drei Regler jeder Karte).
//
// Jedes Preset spielt dieselbe Prüf-Phrase (Akkord, Melodie oben, tiefer Ton). Daraus ein Klang-Fingerabdruck:
//   - Klangfarbe: Energie in 24 Bändern (50 Hz .. 16 kHz), getrennt für Akkord, Melodie und Bass (dB, auf das Maximum bezogen)
//   - Verlauf: Lautstärke in 0.1-s-Schritten (Anschlag, Ausklang, Gate/Stutter, Hallfahne)
//   - Bewegung: Lautstärke-Schwankung, Links/Rechts-Wandern, spektrale Veränderung
//   - Rauschanteil, Stereobreite, Anteil der Energie auf den Obertönen der gespielten Noten (tonal / unharmonisch)
// Abstand = gewichteter Mittelwert der Unterschiede (alles in dB-ähnlichen Einheiten).
#include "TestUtil.h"

#include <thread>
#include <functional>
#include "presets/SourceLibrary.h"

namespace test
{
    namespace
    {
        using namespace ayx::params;

        constexpr double simSr = 48000.0;
        constexpr int nBands = 24, nEnv = 60, fftOrder = 11, fftN = 1 << fftOrder, hop = 1024;
        constexpr double phraseLen = 6.0;

        struct Note { double t0, t1; int note; float vel; };
        const std::vector<Note>& probeNotes()
        {
            static const std::vector<Note> n {
                { 0.0, 1.6, 48, 0.75f }, { 0.0, 1.6, 55, 0.75f }, { 0.0, 1.6, 60, 0.75f }, { 0.0, 1.6, 63, 0.75f },
                { 1.9, 2.2, 72, 0.95f }, { 2.25, 2.55, 75, 0.5f }, { 2.6, 3.2, 79, 0.8f },
                { 3.4, 4.4, 36, 0.9f } };
            return n;
        }

        std::vector<Ev> probePhrase()
        {
            std::vector<Ev> e;
            for (const auto& n : probeNotes()) { e.push_back (on (simSr, n.t0, n.note, n.vel)); e.push_back (off (simSr, n.t1, n.note)); }
            return e;
        }

        struct Print
        {
            std::array<float, nBands * 3> spec {};
            std::array<float, nEnv> env {};
            float mod = 0.f, pan = 0.f, flux = 0.f, flat = 0.f, width = 0.f, harm = 0.f;
            bool silent = false;
        };

        float hzOf (int note) { return 440.f * std::exp2 ((static_cast<float> (note) - 69.f) / 12.f); }

        Print fingerprint (const juce::AudioBuffer<float>& b)
        {
            Print pr;
            const int n = b.getNumSamples();
            const float* L = b.getReadPointer (0);
            const float* R = b.getReadPointer (1);
            juce::dsp::FFT fft (fftOrder);
            std::vector<float> win (fftN), buf (fftN * 2);
            for (int i = 0; i < fftN; ++i) win[static_cast<size_t> (i)] = 0.5f - 0.5f * std::cos (2.f * 3.14159265f * static_cast<float> (i) / fftN);

            // Band-Grenzen
            std::array<int, nBands + 1> edge {};
            for (int k = 0; k <= nBands; ++k)
            {
                const double f = 50.0 * std::pow (16000.0 / 50.0, static_cast<double> (k) / nBands);
                edge[static_cast<size_t> (k)] = std::clamp (static_cast<int> (f / simSr * fftN), 1, fftN / 2);
            }
            const int frames = (n - fftN) / hop;
            std::vector<std::array<double, nBands>> band (static_cast<size_t> (frames));
            std::vector<double> frameE (static_cast<size_t> (frames), 0.0), flatF (static_cast<size_t> (frames), 0.0);
            std::vector<std::vector<float>> mags (static_cast<size_t> (frames));
            double sideE = 0.0, midE = 0.0;
            // Obertöne der Melodie (1.9 .. 3.2 s)
            double harmE = 0.0, totE = 0.0;

            for (int f = 0; f < frames; ++f)
            {
                const int s0 = f * hop;
                std::fill (buf.begin(), buf.end(), 0.f);
                for (int i = 0; i < fftN; ++i) buf[static_cast<size_t> (i)] = 0.5f * (L[s0 + i] + R[s0 + i]) * win[static_cast<size_t> (i)];
                fft.performFrequencyOnlyForwardTransform (buf.data());
                auto& m = mags[static_cast<size_t> (f)];
                m.assign (buf.begin(), buf.begin() + fftN / 2);
                double e = 0.0, logSum = 0.0, linSum = 0.0;
                int cnt = 0;
                for (int k = 0; k < nBands; ++k)
                {
                    double be = 0.0;
                    for (int i = edge[static_cast<size_t> (k)]; i < std::max (edge[static_cast<size_t> (k)] + 1, edge[static_cast<size_t> (k) + 1]); ++i)
                        be += static_cast<double> (m[static_cast<size_t> (i)]) * m[static_cast<size_t> (i)];
                    band[static_cast<size_t> (f)][static_cast<size_t> (k)] = be;
                    e += be;
                }
                for (int i = edge[0]; i < edge[nBands]; ++i)
                {
                    const double p = static_cast<double> (m[static_cast<size_t> (i)]) * m[static_cast<size_t> (i)] + 1e-20;
                    logSum += std::log (p); linSum += p; ++cnt;
                }
                frameE[static_cast<size_t> (f)] = e;
                flatF[static_cast<size_t> (f)] = 10.0 * std::log10 (std::exp (logSum / cnt) / (linSum / cnt));
                for (int i = 0; i < fftN; ++i)
                {
                    const double mid = 0.5 * (L[s0 + i] + R[s0 + i]), side = 0.5 * (L[s0 + i] - R[s0 + i]);
                    midE += mid * mid; sideE += side * side;
                }
                const double t = (s0 + fftN / 2) / simSr;
                if (t > 1.95 && t < 3.15)
                {
                    for (int i = edge[0]; i < edge[nBands]; ++i)
                    {
                        const double p = static_cast<double> (m[static_cast<size_t> (i)]) * m[static_cast<size_t> (i)];
                        totE += p;
                        const double hz = i * simSr / fftN;
                        bool hit = false;
                        for (int note : { 72, 75, 79 })
                        {
                            const double f0 = hzOf (note), h = std::round (hz / f0);
                            if (h >= 1.0 && h <= 40.0 && std::abs (hz - h * f0) < std::max (12.0, h * f0 * 0.012)) { hit = true; break; }
                        }
                        if (hit) harmE += p;
                    }
                }
            }
            const double maxE = *std::max_element (frameE.begin(), frameE.end());
            if (maxE < 1e-12) { pr.silent = true; return pr; }

            // Klangfarbe je Abschnitt (nur hörbare Rahmen)
            const double segs[3][2] = { { 0.0, 1.8 }, { 1.9, 3.3 }, { 3.4, 4.6 } };
            for (int sgi = 0; sgi < 3; ++sgi)
            {
                std::array<double, nBands> acc {};
                for (int f = 0; f < frames; ++f)
                {
                    const double t = (f * hop + fftN / 2) / simSr;
                    if (t < segs[sgi][0] || t > segs[sgi][1] || frameE[static_cast<size_t> (f)] < maxE * 1e-4) continue;
                    for (int k = 0; k < nBands; ++k) acc[static_cast<size_t> (k)] += band[static_cast<size_t> (f)][static_cast<size_t> (k)];
                }
                double mx = 1e-30;
                for (auto v : acc) mx = std::max (mx, v);
                for (int k = 0; k < nBands; ++k)
                    pr.spec[static_cast<size_t> (sgi * nBands + k)] = static_cast<float> (std::max (-60.0, 10.0 * std::log10 (acc[static_cast<size_t> (k)] / mx + 1e-12)));
            }
            // Verlauf (0.1 s)
            for (int e = 0; e < nEnv; ++e)
            {
                double acc = 0.0; int c = 0;
                for (int f = 0; f < frames; ++f)
                {
                    const double t = (f * hop + fftN / 2) / simSr;
                    if (t >= e * 0.1 && t < (e + 1) * 0.1) { acc += frameE[static_cast<size_t> (f)]; ++c; }
                }
                pr.env[static_cast<size_t> (e)] = static_cast<float> (std::max (-50.0, 10.0 * std::log10 ((c > 0 ? acc / c : 0.0) / maxE + 1e-12)));
            }
            // Bewegung: Schwankung der Lautstärke (fein, 256er Raster) während gehaltener Töne, und spektrale Veränderung
            {
                const int h2 = 256;
                std::vector<double> r;
                for (int s = static_cast<int> (0.3 * simSr); s + h2 < static_cast<int> (1.6 * simSr); s += h2)
                {
                    double a = 0.0;
                    for (int i = 0; i < h2; ++i) a += static_cast<double> (L[s + i]) * L[s + i] + static_cast<double> (R[s + i]) * R[s + i];
                    r.push_back (10.0 * std::log10 (a / h2 + 1e-14));
                }
                // Hochpass über die Hüllkurve (Schwankungen schneller als ca. 2 Hz)
                double dev = 0.0, sm = r.empty() ? 0.0 : r[0];
                for (auto v : r) { sm += 0.06 * (v - sm); dev += (v - sm) * (v - sm); }
                pr.mod = static_cast<float> (std::sqrt (dev / std::max<size_t> (1, r.size())));
                // Stereo-Bewegung: Schwankung der Links/Rechts-Balance (Auto-Pan, wandernde Stimmen)
                std::vector<double> bal;
                for (int s = static_cast<int> (0.3 * simSr); s + h2 < static_cast<int> (1.6 * simSr); s += h2)
                {
                    double el = 0.0, er = 0.0;
                    for (int i = 0; i < h2; ++i) { el += static_cast<double> (L[s + i]) * L[s + i]; er += static_cast<double> (R[s + i]) * R[s + i]; }
                    bal.push_back (10.0 * std::log10 ((el + 1e-14) / (er + 1e-14)));
                }
                double bdev = 0.0, bsm = bal.empty() ? 0.0 : bal[0];
                for (auto v : bal) { bsm += 0.06 * (v - bsm); bdev += (v - bsm) * (v - bsm); }
                pr.pan = static_cast<float> (std::min (6.0, std::sqrt (bdev / std::max<size_t> (1, bal.size()))));
                double fl = 0.0; int c = 0;
                for (int f = 1; f < frames; ++f)
                {
                    if (frameE[static_cast<size_t> (f)] < maxE * 1e-3) continue;
                    double d = 0.0;
                    for (int k = 0; k < nBands; ++k)
                    {
                        const double a = 10.0 * std::log10 (band[static_cast<size_t> (f)][static_cast<size_t> (k)] / frameE[static_cast<size_t> (f)] + 1e-9);
                        const double b0 = 10.0 * std::log10 (band[static_cast<size_t> (f - 1)][static_cast<size_t> (k)] / std::max (frameE[static_cast<size_t> (f - 1)], 1e-20) + 1e-9);
                        d += std::abs (std::max (a, -60.0) - std::max (b0, -60.0));
                    }
                    fl += d / nBands; ++c;
                }
                pr.flux = static_cast<float> (c > 0 ? fl / c : 0.0);
            }
            double fs = 0.0, fw = 0.0;
            for (int f = 0; f < frames; ++f) { const double w = frameE[static_cast<size_t> (f)]; fs += flatF[static_cast<size_t> (f)] * w; fw += w; }
            pr.flat = static_cast<float> (fs / std::max (fw, 1e-30));
            pr.width = static_cast<float> (10.0 * std::log10 ((sideE + 1e-14) / (midE + 1e-14)));
            pr.width = std::max (pr.width, -30.f);
            pr.harm = static_cast<float> (10.0 * std::log10 ((harmE + 1e-20) / (totE + 1e-20)));
            pr.harm = std::max (pr.harm, -20.f);
            return pr;
        }

        struct Parts { float spec, env, move, noise, width, harm, total; };

        Parts distance (const Print& a, const Print& b)
        {
            Parts p {};
            double s = 0.0;
            for (size_t i = 0; i < a.spec.size(); ++i) { const double d = a.spec[i] - b.spec[i]; s += d * d; }
            p.spec = static_cast<float> (std::sqrt (s / a.spec.size()));
            s = 0.0;
            for (size_t i = 0; i < a.env.size(); ++i) { const double d = a.env[i] - b.env[i]; s += d * d; }
            p.env = static_cast<float> (std::sqrt (s / a.env.size()));
            p.move = std::sqrt (std::pow (2.f * (a.mod - b.mod), 2.f) + std::pow (2.f * (a.pan - b.pan), 2.f) + std::pow (a.flux - b.flux, 2.f));
            p.noise = std::abs (a.flat - b.flat);
            p.width = std::abs (a.width - b.width);
            p.harm = std::abs (a.harm - b.harm);
            p.total = std::sqrt (p.spec * p.spec + p.env * p.env + 0.6f * p.move * p.move + 0.5f * p.noise * p.noise
                                 + 0.25f * p.width * p.width + 0.6f * p.harm * p.harm);
            return p;
        }

        juce::String describe (const Parts& p)
        {
            return "Farbe " + juce::String (p.spec, 1) + ", Verlauf " + juce::String (p.env, 1) + ", Bewegung " + juce::String (p.move, 1)
                   + ", Rauschen " + juce::String (p.noise, 1) + ", Breite " + juce::String (p.width, 1) + ", Obertoene " + juce::String (p.harm, 1);
        }

        struct Variant { juce::String what; std::vector<std::pair<int, float>> sets; };

        float nudged (int idx, float value, float delta01)
        {
            const auto& d = def (idx);
            const auto r = rangeOf (d);
            return r.convertFrom0to1 (std::clamp (r.convertTo0to1 (std::clamp (value, d.min, d.max)) + delta01, 0.f, 1.f));
        }

        // "ein Stueck drehen": XY-Feld in 8 Richtungen, GRIT, MOTION, BLEND, die drei Regler jeder aktiven Karte (je +/- 25 %)
        std::vector<Variant> variantsFor (const ayx::Preset& pr)
        {
            std::vector<Variant> v;
            const auto val = [&pr] (int i) { return pr.values[static_cast<size_t> (i)]; };
            const float d = 0.25f;
            for (int dx : { -1, 0, 1 })
                for (int dy : { -1, 0, 1 })
                {
                    if (dx == 0 && dy == 0) continue;
                    Variant x { "XY " + juce::String (dx > 0 ? "hell" : dx < 0 ? "dunkel" : "") + juce::String (dy > 0 ? "+gross" : dy < 0 ? "+trocken" : ""), {} };
                    if (dx != 0) x.sets.push_back ({ Mood, nudged (Mood, val (Mood), dx * d) });
                    if (dy != 0) x.sets.push_back ({ Space, nudged (Space, val (Space), dy * d) });
                    v.push_back (x);
                }
            for (int m : { Grit, Motion })
                for (int s : { -1, 1 }) v.push_back ({ def (m).label + (s > 0 ? " +" : " -"), { { m, nudged (m, val (m), s * d) } } });
            const bool aOn = val (AOn) > 0.5f, bOn = val (BOn) > 0.5f;
            if (aOn && bOn)
                for (int s : { -1, 1 }) v.push_back ({ juce::String ("BLEND") + (s > 0 ? " +" : " -"), { { Blend, nudged (Blend, val (Blend), s * d) } } });
            static const int knobs[9][3] = {
                { ABellBright, ABellDecay, ABellInharm }, { APluckDamp, APluckPick, APluckDecay }, { APadMorph, APadUnison, AAttack },
                { AAirVowel, AAirBreath, AAirVibrato }, { AKeysTone, AKeysDecay, AKeysWarm }, { AVoxVowel, AVoxFormant, AVoxMove },
                { AGrainDensity, AGrainSize, AGrainSpread }, { ATineTone, ATineBark, ATineDecay },
                { ABodyTone, ABodyLife, ACutoff } };    // BODY: der Instrument-Wähler zählt wie ein Klangwechsel, nicht wie ein Dreh
            for (int L = 0; L < 2; ++L)
            {
                if (! (L == 0 ? aOn : bOn)) continue;
                const int e = std::clamp (juce::roundToInt (val (lp (L, AEngine))), 0, 8);
                for (int k = 0; k < 3; ++k)
                {
                    const int idx = lp (L, knobs[e][k]);
                    for (int s : { -1, 1 })
                        v.push_back ({ juce::String (L == 0 ? "A " : "B ") + def (idx).label + (s > 0 ? " +" : " -"), { { idx, nudged (idx, val (idx), s * d) } } });
                }
            }
            return v;
        }

        Print renderPrint (int presetIndex, const std::vector<std::pair<int, float>>& sets)
        {
            auto p = makeProc (simSr, 512);
            p->applyFactoryPreset (presetIndex);
            for (const auto& s : sets) set (*p, s.first, s.second);
            set (*p, Humanize, 0.f);
            return fingerprint (render (*p, probePhrase(), simSr, phraseLen, 512));
        }

        template <typename Fn>
        void parallel (int count, Fn&& fn)
        {
            const int threads = std::max (1, std::min (8, static_cast<int> (std::thread::hardware_concurrency())));
            std::atomic<int> next { 0 };
            std::vector<std::thread> pool;
            for (int t = 0; t < threads; ++t)
                pool.emplace_back ([&] { for (int i = next++; i < count; i = next++) fn (i); });
            for (auto& t : pool) t.join();
        }
    }

    // Grenzen (dB-ähnliche Einheiten). Kalibriert an den alten Fast-Duplikaten (Abstand 3..8) und deutlich verschiedenen Klängen (11..20).
    constexpr float minPresetDistance = 10.f;    // zwei Presets, so wie sie geladen werden
    constexpr float minVariantDistance = 8.f;    // ein Preset ein Stück gedreht gegen jedes andere Preset
    // Klänge werden trocken verglichen (ohne die Effekte ihres Presets) - darum liegt die Grenze etwas tiefer als bei Presets
    constexpr float minSourceDistance = 8.f;           // zwei Klänge für Sound A/B
    constexpr float minSourceVariantDistance = 6.5f;   // ein Klang ein Stück gedreht gegen jeden anderen

    namespace
    {
        // gemeinsamer Ablauf für Presets und Klänge
        void similarityCore (Ctx& ctx, int n, const std::function<juce::String (int)>& name,
                             const std::function<Print (int, const std::vector<std::pair<int, float>>&)>& renderOne,
                             const std::function<std::vector<Variant> (int)>& variants,
                             bool withVariants, const juce::File& report, float minPreset, float minVariant, const juce::String& what)
        {
            std::vector<Print> base (static_cast<size_t> (n));
            parallel (n, [&] (int i) { base[static_cast<size_t> (i)] = renderOne (i, {}); });

            juce::String rep;
            int worstA = -1, worstB = -1;
            float worst = 1e9f;
            std::vector<float> nearest (static_cast<size_t> (n), 1e9f);
            std::vector<int> nearestIdx (static_cast<size_t> (n), -1);
            for (int a = 0; a < n; ++a)
                for (int b = a + 1; b < n; ++b)
                {
                    const auto d = distance (base[static_cast<size_t> (a)], base[static_cast<size_t> (b)]);
                    if (d.total < nearest[static_cast<size_t> (a)]) { nearest[static_cast<size_t> (a)] = d.total; nearestIdx[static_cast<size_t> (a)] = b; }
                    if (d.total < nearest[static_cast<size_t> (b)]) { nearest[static_cast<size_t> (b)] = d.total; nearestIdx[static_cast<size_t> (b)] = a; }
                    if (d.total < worst) { worst = d.total; worstA = a; worstB = b; }
                    if (d.total < minPreset)
                        ctx.check (false, name (a) + " klingt wie " + name (b) + ": Abstand " + juce::String (d.total, 1) + " (" + describe (d) + ")");
                }
            for (int i = 0; i < n; ++i)
            {
                ctx.check (! base[static_cast<size_t> (i)].silent, name (i) + " erzeugt Klang");
                rep << juce::String (nearest[static_cast<size_t> (i)], 1).paddedLeft (' ', 6) << "  " << name (i) << "  ->  " << name (nearestIdx[static_cast<size_t> (i)]) << "\n";
            }
            if (worstA >= 0)
                ctx.check (worst >= minPreset, "kleinster Abstand zweier " + what + " " + juce::String (worst, 1) + " (" + name (worstA) + " / " + name (worstB)
                                                + ", Grenze " + juce::String (minPreset, 1) + ")");

            std::vector<float> varMin (static_cast<size_t> (n * n), 1e9f);      // [gedreht][anderes]
            if (withVariants)
            {
                struct Job { int item; Variant v; };
                std::vector<Job> jobs;
                for (int i = 0; i < n; ++i)
                    for (auto& v : variants (i)) jobs.push_back ({ i, v });
                std::vector<Print> vp (jobs.size());
                parallel (static_cast<int> (jobs.size()), [&] (int j) { vp[static_cast<size_t> (j)] = renderOne (jobs[static_cast<size_t> (j)].item, jobs[static_cast<size_t> (j)].v.sets); });
                float worstV = 1e9f;
                juce::String worstText;
                int bad = 0;
                std::vector<float> nearestV (static_cast<size_t> (n), 1e9f);
                for (size_t j = 0; j < jobs.size(); ++j)
                    for (int q = 0; q < n; ++q)
                    {
                        if (q == jobs[j].item) continue;
                        const auto d = distance (vp[j], base[static_cast<size_t> (q)]);
                        auto& vm = varMin[static_cast<size_t> (jobs[j].item * n + q)];
                        vm = std::min (vm, d.total);
                        auto& nv = nearestV[static_cast<size_t> (jobs[j].item)];
                        nv = std::min (nv, d.total);
                        if (d.total < worstV) { worstV = d.total; worstText = name (jobs[j].item) + " (" + jobs[j].v.what + ") ~ " + name (q); }
                        if (d.total < minVariant)
                        {
                            ++bad;
                            ctx.check (false, name (jobs[j].item) + " mit " + jobs[j].v.what + " klingt wie " + name (q) + ": Abstand " + juce::String (d.total, 1)
                                              + " (" + describe (d) + ")");
                        }
                    }
                ctx.check (bad == 0, juce::String (jobs.size()) + " gedrehte Fassungen gegen " + juce::String (n) + " " + what + ": kleinster Abstand "
                                     + juce::String (worstV, 1) + " (" + worstText + ", Grenze " + juce::String (minVariant, 1) + ")");
                rep << "\n--- gedreht: kleinster Abstand je Eintrag ---\n";
                for (int i = 0; i < n; ++i) rep << juce::String (nearestV[static_cast<size_t> (i)], 1).paddedLeft (' ', 6) << "  " << name (i) << "\n";
            }
            if (report != juce::File())
            {
                report.replaceWithText (rep);
                juce::String csv ("a;b;base;var_ab;var_ba\n");
                for (int a = 0; a < n; ++a)
                    for (int b = a + 1; b < n; ++b)
                        csv << name (a) << ";" << name (b) << ";" << juce::String (distance (base[static_cast<size_t> (a)], base[static_cast<size_t> (b)]).total, 2) << ";"
                            << juce::String (varMin[static_cast<size_t> (a * n + b)], 2) << ";" << juce::String (varMin[static_cast<size_t> (b * n + a)], 2) << "\n";
                report.withFileExtension ("csv").replaceWithText (csv);
            }
        }

        // Klang allein auf Sound A, alles andere Standard
        ayx::Preset sourcePreset (int i)
        {
            const auto& src = ayx::SourceLibrary::all().getReference (i);
            ayx::Preset pr;
            for (const auto& d : defs()) pr.values[static_cast<size_t> (d.index)] = d.def;
            ayx::SourceLibrary::applyTo (src, pr.values, 0);
            pr.values[static_cast<size_t> (BOn)] = 0.f;
            pr.name = src.name;
            pr.category = (src.family == "Pads" || src.family == "Choirs" || src.family == "Particles") ? "Pads" : "Keys";
            return pr;
        }

        Print renderSourcePrint (int i, const std::vector<std::pair<int, float>>& sets)
        {
            auto p = makeProc (simSr, 512);
            p->applyPreset (sourcePreset (i), "source");
            for (const auto& s : sets) set (*p, s.first, s.second);
            set (*p, Humanize, 0.f);
            return fingerprint (render (*p, probePhrase(), simSr, phraseLen, 512));
        }

        // am Klang drehen: die drei Regler der Karte und das XY-Feld (je +/- 25 %)
        std::vector<Variant> sourceVariants (int i)
        {
            const auto pr = sourcePreset (i);
            std::vector<Variant> v;
            const auto val = [&pr] (int k) { return pr.values[static_cast<size_t> (k)]; };
            for (int m : { Mood, Space })
                for (int sg : { -1, 1 }) v.push_back ({ def (m).label + (sg > 0 ? " +" : " -"), { { m, nudged (m, val (m), sg * 0.25f) } } });
            static const int knobs[9][3] = {
                { ABellBright, ABellDecay, ABellInharm }, { APluckDamp, APluckPick, APluckDecay }, { APadMorph, APadUnison, AAttack },
                { AAirVowel, AAirBreath, AAirVibrato }, { AKeysTone, AKeysDecay, AKeysWarm }, { AVoxVowel, AVoxFormant, AVoxMove },
                { AGrainDensity, AGrainSize, AGrainSpread }, { ATineTone, ATineBark, ATineDecay },
                { ABodyTone, ABodyLife, ACutoff } };    // BODY: der Instrument-Wähler zählt wie ein Klangwechsel, nicht wie ein Dreh
            const int e = std::clamp (juce::roundToInt (val (AEngine)), 0, 8);
            for (int k = 0; k < 3; ++k)
                for (int sg : { -1, 1 })
                    v.push_back ({ def (knobs[e][k]).label + (sg > 0 ? " +" : " -"), { { knobs[e][k], nudged (knobs[e][k], val (knobs[e][k]), sg * 0.25f) } } });
            return v;
        }
    }

    void similarityTests (Ctx& ctx, bool withVariants, const juce::File& report, float tolerance)
    {
        // tolerance: im normalen Testlauf 0.5 (andere Compiler/Plattformen rechnen minimal anders),
        // beim Bauen von Presets (--similarity) 0 = die vollen Grenzen
        ctx.begin (withVariants ? "Presets: keine Doppelten, auch nicht nach Drehen an den Hauptreglern" : "Presets: keine Doppelten");
        const auto& list = ayx::PresetLibrary::factory();
        similarityCore (ctx, list.size(), [&list] (int i) { return list.getReference (i).category + "/" + list.getReference (i).name; },
                        [] (int i, const std::vector<std::pair<int, float>>& sets) { return renderPrint (i, sets); },
                        [&list] (int i) { return variantsFor (list.getReference (i)); },
                        withVariants, report, minPresetDistance - tolerance, minVariantDistance - tolerance, "Presets");
    }

    void sourceSimilarityTests (Ctx& ctx, bool withVariants, const juce::File& report, float tolerance)
    {
        ctx.begin (withVariants ? "Klaenge fuer Sound A/B: jeder anders, auch nach Drehen an Karte und XY-Feld" : "Klaenge fuer Sound A/B: jeder anders");
        const auto& list = ayx::SourceLibrary::all();
        similarityCore (ctx, list.size(), [&list] (int i) { return list.getReference (i).family + "/" + list.getReference (i).name; },
                        [] (int i, const std::vector<std::pair<int, float>>& sets) { return renderSourcePrint (i, sets); },
                        [] (int i) { return sourceVariants (i); },
                        withVariants, report, minSourceDistance - tolerance, minSourceVariantDistance - tolerance, "Klaenge");
    }

    // Lautheit jedes Klangs allein (fuer Tools/level_sources.py)
    void sourceLevels()
    {
        const auto& list = ayx::SourceLibrary::all();
        for (int i = 0; i < list.size(); ++i)
        {
            double len = 0.0;
            const auto pr = sourcePreset (i);
            const auto phrase = phraseFor (pr, simSr, len);
            auto p = makeProc (simSr, 512);
            p->applyPreset (pr, "source");
            const auto b = render (*p, phrase, simSr, len + 3.0, 512);
            std::printf ("%-28s %-10s  %6.1f LUFS  peak %6.1f dBFS\n", list.getReference (i).name.toRawUTF8(), list.getReference (i).family.toRawUTF8(),
                         static_cast<double> (loudnessLUFS (b)), static_cast<double> (dB (peak (b))));
        }
    }

    // Abstände zwischen beliebigen Preset-Paaren (Kalibrierung): NightTests --sim-pairs "A|B" "C|D" ...
    void similarityPairs (const juce::StringArray& pairs)
    {
        const auto& list = ayx::PresetLibrary::factory();
        auto find = [&list] (const juce::String& nm) { for (int i = 0; i < list.size(); ++i) if (list.getReference (i).name == nm) return i; return -1; };
        for (auto& pq : pairs)
        {
            const int a = find (pq.upToFirstOccurrenceOf ("|", false, false)), b = find (pq.fromFirstOccurrenceOf ("|", false, false));
            if (a < 0 || b < 0) { std::printf ("?? %s\n", pq.toRawUTF8()); continue; }
            const auto d = distance (renderPrint (a, {}), renderPrint (b, {}));
            std::printf ("%6.1f  %s  (%s)\n", static_cast<double> (d.total), pq.toRawUTF8(), describe (d).toRawUTF8());
        }
    }
}
