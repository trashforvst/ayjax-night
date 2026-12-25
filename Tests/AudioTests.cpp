#include "TestUtil.h"
#include "engines/BellEngine.h"
#include "dsp/Tape.h"
#include <random>

using namespace ayx;
using namespace ayx::params;

namespace test
{
    namespace
    {
        constexpr double SR = 48000.0;

        // Sauberer Messklang: Makros neutral und ohne Tabelle, keine Effekte, keine Bewegung
        void cleanSetup (Proc& p, int engine)
        {
            p.setMacroTable (MacroTable {});
            for (const auto& d : defs()) set (p, d.index, d.def);
            set (p, AEngine, static_cast<float> (engine));
            set (p, TapeOn, 0.f); set (p, RevOn, 0.f);
            set (p, TapeNoise, 0.f);
            set (p, DriftPitch, 0.f); set (p, DriftCutoff, 0.f); set (p, DriftPan, 0.f);
            set (p, ACutoff, 20000.f); set (p, AFenvAmt, 0.f); set (p, AKeytrack, 0.f);
            set (p, Width, 100.f);
        }

        // Klick-Maß: größte zweite Differenz im Verhältnis zu ihrem Effektivwert in einem 20-ms-Fenster drumherum.
        // Sinus ~1.4, Akkorde ~3, Knack (Sprung) >> 10.
        float clickScore (const juce::AudioBuffer<float>& b, int& where)
        {
            float worst = 0.f;
            where = -1;
            const int n = b.getNumSamples(), win = static_cast<int> (0.01 * SR);
            for (int c = 0; c < b.getNumChannels(); ++c)
            {
                const float* x = b.getReadPointer (c);
                std::vector<float> d2 (static_cast<size_t> (n), 0.f);
                for (int i = 2; i < n; ++i) d2[static_cast<size_t> (i)] = x[i] - 2.f * x[i - 1] + x[i - 2];
                std::vector<double> cum (static_cast<size_t> (n + 1), 0.0), cumX (static_cast<size_t> (n + 1), 0.0);
                for (int i = 0; i < n; ++i)
                {
                    cum[static_cast<size_t> (i + 1)] = cum[static_cast<size_t> (i)] + static_cast<double> (d2[static_cast<size_t> (i)]) * d2[static_cast<size_t> (i)];
                    cumX[static_cast<size_t> (i + 1)] = cumX[static_cast<size_t> (i)] + static_cast<double> (x[i]) * x[i];
                }
                for (int i = 2; i < n; ++i)
                {
                    const int a = std::max (0, i - win), e = std::min (n, i + win);
                    const double sigRms = std::sqrt ((cumX[static_cast<size_t> (e)] - cumX[static_cast<size_t> (a)]) / (e - a));
                    if (sigRms < 3.0e-4) continue;                 // fast Stille: nicht bewerten
                    const double r = std::sqrt ((cum[static_cast<size_t> (e)] - cum[static_cast<size_t> (a)]) / (e - a));
                    const float s = static_cast<float> (std::abs (d2[static_cast<size_t> (i)]) / std::max (r, 1e-9));
                    if (s > worst && std::abs (d2[static_cast<size_t> (i)]) > 5.0e-4f) { worst = s; where = i; }
                }
            }
            return worst;
        }

        // Anteil der Energie in Spektral-SPITZEN, die NICHT bei erwarteten Teiltönen liegen (= Spiegelfrequenzen), in dB.
        // Nur Spitzen zählen: die Flanken abklingender Teiltöne (kein Aliasing) werden so nicht mitgezählt.
        float aliasRatioDb (const juce::AudioBuffer<float>& b, int ch, int start, int len, const std::vector<float>& partials, juce::String* detail = nullptr)
        {
            int n = 0;
            const auto p = powerSpectrum (b, ch, start, len, n);
            const float binHz = static_cast<float> (SR) / static_cast<float> (n);
            std::vector<char> legit (p.size(), 0);
            for (float f : partials)
            {
                if (f <= 0.f || f >= static_cast<float> (SR) * 0.5f) continue;
                const float tol = std::max (5.f * binHz, 0.004f * f);
                const int lo = std::max (0, static_cast<int> ((f - tol) / binHz)), hi = std::min (static_cast<int> (p.size()) - 1, static_cast<int> ((f + tol) / binHz) + 1);
                for (int i = lo; i <= hi; ++i) legit[static_cast<size_t> (i)] = 1;
            }
            double tot = 0.0, bad = 0.0, worstPeak = 0.0;
            float worstF = 0.f;
            const size_t i0 = static_cast<size_t> (30.f / binHz) + 2;
            for (size_t i = i0 - 2; i < p.size(); ++i) tot += p[i];
            for (size_t i = i0; i + 2 < p.size(); ++i)
            {
                if (legit[i]) continue;
                if (p[i] > p[i - 1] && p[i] >= p[i + 1] && p[i] > p[i - 2] && p[i] >= p[i + 2])
                {
                    const double e = p[i - 2] + p[i - 1] + p[i] + p[i + 1] + p[i + 2];
                    bad += e;
                    if (e > worstPeak) { worstPeak = e; worstF = static_cast<float> (i) * binHz; }
                }
            }
            if (detail != nullptr)
                *detail = "staerkste fremde Spitze " + juce::String (10.0 * std::log10 (std::max (worstPeak, 1e-30) / std::max (tot, 1e-30)), 1) + " dB bei " + juce::String (worstF, 0) + " Hz";
            return static_cast<float> (10.0 * std::log10 (std::max (bad, 1e-30) / std::max (tot, 1e-30)));
        }

        // lokaler Median des Spektrums (für "tonale" Spitzen, die deutlich aus dem Rauschteppich ragen)
        std::vector<float> localMedian (const std::vector<float>& p, int half)
        {
            std::vector<float> m (p.size(), 0.f);
            std::vector<float> tmp;
            for (size_t i = 0; i < p.size(); i += 8)
            {
                const size_t a = i > static_cast<size_t> (half) ? i - static_cast<size_t> (half) : 0, e = std::min (p.size(), i + static_cast<size_t> (half));
                tmp.assign (p.begin() + static_cast<long> (a), p.begin() + static_cast<long> (e));
                std::nth_element (tmp.begin(), tmp.begin() + static_cast<long> (tmp.size() / 2), tmp.end());
                for (size_t j = i; j < std::min (p.size(), i + 8); ++j) m[j] = tmp[tmp.size() / 2];
            }
            return m;
        }

        // Aliasing durch Vergleich mit einer Referenz bei 192 kHz: tonale Spitzen im 48-kHz-Klang, die es in der
        // Referenz (gleiche Auflösung in Hz) nicht gibt, sind Spiegelfrequenzen. Ergebnis in dB relativ zur Gesamtenergie bis 20 kHz.
        float extraPeaksDb (const juce::AudioBuffer<float>& b48, const juce::AudioBuffer<float>& b192, int ch, double t0, double seconds, juce::String* detail, double refRate = 192000.0)
        {
            int n48 = 0, n192 = 0;
            const auto p48 = powerSpectrum (b48, ch, static_cast<int> (t0 * 48000.0), static_cast<int> (seconds * 48000.0), n48);
            const auto p192 = powerSpectrum (b192, ch, static_cast<int> (t0 * refRate), static_cast<int> (seconds * refRate), n192);
            const float bin48 = 48000.f / static_cast<float> (n48), bin192 = static_cast<float> (refRate) / static_cast<float> (n192);
            double tot48 = 0.0, tot192 = 0.0;
            const size_t top48 = static_cast<size_t> (20000.f / bin48), top192 = static_cast<size_t> (20000.f / bin192);
            for (size_t i = 2; i < top48; ++i) tot48 += p48[i];
            for (size_t i = 2; i < top192; ++i) tot192 += p192[i];
            const auto med = localMedian (p48, 64);
            double bad = 0.0, worst = 0.0;
            float worstF = 0.f;
            for (size_t i = static_cast<size_t> (40.f / bin48); i + 2 < top48; ++i)
            {
                if (! (p48[i] > p48[i - 1] && p48[i] >= p48[i + 1] && p48[i] > 16.f * med[i])) continue;
                const double e = (p48[i - 1] + p48[i] + p48[i + 1]) / tot48;
                const float f = static_cast<float> (i) * bin48;
                const int j = static_cast<int> (f / bin192);
                double ref = 0.0;
                for (int k = std::max (1, j - 4); k <= j + 4 && k < static_cast<int> (p192.size()); ++k) ref = std::max (ref, static_cast<double> (p192[static_cast<size_t> (k)]));
                ref = ref * 3.0 / tot192;
                if (e > 30.0 * ref) { bad += e; if (e > worst) { worst = e; worstF = f; } }
            }
            if (detail != nullptr) *detail = "staerkste fremde Spitze " + juce::String (10.0 * std::log10 (std::max (worst, 1e-30)), 1) + " dB bei " + juce::String (worstF, 0) + " Hz";
            return static_cast<float> (10.0 * std::log10 (std::max (bad, 1e-30)));
        }

        float midiHz (float note) { return 440.f * std::pow (2.f, (note - 69.f) / 12.f); }

        // Tonhöhe einer Note aus zwei absichtlich gegeneinander verstimmten Strängen (BELL +/-3.5 ct, PLUCK +/-1.5 ct):
        // im Spektrum der Mitte die stärkste Spitze und ihren Partner (2..12 ct daneben) suchen, Mittel der beiden.
        // centsL/centsR: Lage der beiden Spitzen (zur Kontrolle).
        float measureStereo (const juce::AudioBuffer<float>& b, int start, int len, float expected, float* centsL = nullptr, float* centsR = nullptr)
        {
            int n = 0;
            const auto p = powerSpectrum (b, -1, start, len, n);
            const float binHz = static_cast<float> (SR) / static_cast<float> (n);
            auto interp = [&] (int i)
            {
                const float a = std::log (p[static_cast<size_t> (i - 1)] + 1e-30f), m = std::log (p[static_cast<size_t> (i)] + 1e-30f), c = std::log (p[static_cast<size_t> (i + 1)] + 1e-30f);
                const float d = a - 2.f * m + c;
                return (static_cast<float> (i) + (std::abs (d) > 1e-12f ? 0.5f * (a - c) / d : 0.f)) * binHz;
            };
            const int lo = static_cast<int> (expected * 0.94f / binHz), hi = static_cast<int> (expected * 1.06f / binHz);
            int best = lo;
            for (int i = lo; i <= hi; ++i) if (p[static_cast<size_t> (i)] > p[static_cast<size_t> (best)]) best = i;
            const float f1 = interp (best);
            int partner = -1;
            for (int i = lo + 1; i < hi; ++i)
            {
                const float c = std::abs (cents (static_cast<float> (i) * binHz, f1));
                if (c < 2.f || c > 12.f) continue;
                if (! (p[static_cast<size_t> (i)] > p[static_cast<size_t> (i - 1)] && p[static_cast<size_t> (i)] >= p[static_cast<size_t> (i + 1)])) continue;
                if (p[static_cast<size_t> (i)] < p[static_cast<size_t> (best)] * 1.0e-3f) continue;
                if (partner < 0 || p[static_cast<size_t> (i)] > p[static_cast<size_t> (partner)]) partner = i;
            }
            if (partner < 0)
            {
                // Stränge liegen zu dicht (tiefe Töne): links/rechts getrennt messen - jede Seite wird von "ihrem" Strang dominiert
                const float fl = peakFrequency (b, 0, start, len, SR, expected * 0.94f, expected * 1.06f);
                const float fr = peakFrequency (b, 1, start, len, SR, expected * 0.94f, expected * 1.06f);
                if (centsL) *centsL = cents (fl, expected);
                if (centsR) *centsR = cents (fr, expected);
                return std::sqrt (fl * fr);
            }
            const float f2 = interp (partner);
            if (centsL) *centsL = cents (std::min (f1, f2), expected);
            if (centsR) *centsR = cents (std::max (f1, f2), expected);
            return std::sqrt (f1 * f2);
        }
    }

    //==============================================================================
    void voiceTests (Ctx& ctx)
    {
        ctx.begin ("Stimmen und MIDI");

        // 1) jedes Preset: Ton an/aus, danach Stille, keine Hänger
        for (int i = 0; i < PresetLibrary::factory().size(); ++i)
        {
            auto p = makeProc (SR, 256);
            p->applyFactoryPreset (i);
            const auto name = PresetLibrary::factory().getReference (i).name;
            auto b = render (*p, { on (SR, 0.0, 60, 0.9f), on (SR, 0.05, 67, 0.7f), off (SR, 0.6, 60), off (SR, 0.7, 67) }, SR, 30.0, 256);
            const float pk = peak (b), tail = peak (b, b.getNumSamples() - static_cast<int> (SR));
            ctx.check (allFinite (b), name + ": keine NaN/Inf");
            ctx.check (pk > 0.01f && pk < 0.995f, name + ": Pegel ok (Spitze " + juce::String (dB (pk), 1) + " dBFS)");
            ctx.check (dB (tail) < -100.f, name + ": Stille nach dem Ausklingen (letzte Sekunde " + juce::String (dB (tail), 1) + " dBFS)");
            ctx.check (p->synth.activeVoices() == 0, name + ": keine Haenger-Noten (aktive Stimmen " + juce::String (p->synth.activeVoices()) + ")");
        }

        // 2) Knackfreiheit: Stehlen, Pedal, Mono/Legato/Glide, Pitch Bend, Note-Off, All Notes Off
        for (int engine : { 0, 1 })
        {
            auto p = makeProc (SR, 128);
            cleanSetup (*p, engine);
            set (*p, ABellBright, 0.f); set (*p, ABellInharm, 0.f); set (*p, ABellDecay, 20.f);
            set (*p, APluckDamp, 70.f); set (*p, APluckDecay, 12.f);
            set (*p, AAttack, 20.f); set (*p, ARelease, 60.f); set (*p, ASustain, 100.f); set (*p, ADecay, 2000.f);
            set (*p, Glide, 80.f);
            set (*p, Out, -12.f);           // 16 Stimmen gleichzeitig: Begrenzer heraushalten, es geht um die Stimmen selbst

            std::vector<Ev> ev;
            // 16 gehaltene Noten, dann 8 weitere: Stehlen
            for (int i = 0; i < 16; ++i) ev.push_back (on (SR, 0.02 * i, 48 + (i * 7) % 24, 0.5f + 0.02f * static_cast<float> (i)));
            for (int i = 0; i < 8; ++i) ev.push_back (on (SR, 0.6 + 0.05 * i, 50 + (i * 5) % 22, 0.7f));
            for (int i = 0; i < 128; ++i) ev.push_back (off (SR, 1.4, i));
            // Pedal
            ev.push_back (cc (SR, 1.6, 64, 127));
            ev.push_back (on (SR, 1.62, 60, 0.8f)); ev.push_back (off (SR, 1.75, 60));
            ev.push_back (on (SR, 1.80, 64, 0.8f)); ev.push_back (off (SR, 1.90, 64));
            ev.push_back (on (SR, 1.95, 60, 0.6f));                  // gleiche Taste, gehalten vom Pedal -> neu anschlagen
            ev.push_back (cc (SR, 2.3, 64, 0));
            ev.push_back (off (SR, 2.35, 60));
            // Pitch Bend hin und her
            for (int i = 0; i <= 40; ++i) ev.push_back (bend (SR, 2.5 + 0.01 * i, 8192 + static_cast<int> (8191.0 * std::sin (i * 0.3))));
            ev.push_back (on (SR, 2.45, 62, 0.8f)); ev.push_back (off (SR, 3.0, 62));
            ev.push_back (bend (SR, 3.05, 8192));
            // gleiche Taste sehr schnell hintereinander
            for (int i = 0; i < 20; ++i) { ev.push_back (on (SR, 3.2 + 0.03 * i, 57, 0.8f)); ev.push_back (off (SR, 3.21 + 0.03 * i, 57)); }
            // All Notes Off und All Sound Off
            for (int i = 0; i < 6; ++i) ev.push_back (on (SR, 4.0 + 0.01 * i, 55 + i * 2, 0.7f));
            ev.push_back (cc (SR, 4.4, 123, 0));
            for (int i = 0; i < 6; ++i) ev.push_back (on (SR, 4.8 + 0.01 * i, 55 + i * 2, 0.7f));
            ev.push_back (cc (SR, 5.2, 120, 0));

            int maxVoices = 0;
            auto b = render (*p, ev, SR, 5.8, 128, [&] (int) { maxVoices = std::max (maxVoices, p->synth.activeVoices()); });

            // Mono: Legato, Neuanschlag, Glide (eine Stimme: voller Pegel)
            set (*p, PolyMode, 1.f);
            set (*p, Out, 0.f);
            std::vector<Ev> mono;
            mono.push_back (on (SR, 0.0, 57, 0.8f)); mono.push_back (on (SR, 0.3, 64, 0.8f));     // legato
            mono.push_back (off (SR, 0.6, 64));                                                     // zurück zur 57
            mono.push_back (off (SR, 0.9, 57));
            mono.push_back (on (SR, 1.0, 60, 0.8f)); mono.push_back (off (SR, 1.2, 60));
            mono.push_back (on (SR, 1.25, 62, 0.8f));                                              // Neuanschlag im Ausklingen
            mono.push_back (off (SR, 1.6, 62));
            int maxMono = 0;
            auto m = render (*p, mono, SR, 2.2, 128, [&] (int) { maxMono = std::max (maxMono, p->synth.activeVoices()); });

            const juce::String en = engine == 0 ? "BELL" : "PLUCK";
            if (juce::SystemStats::getEnvironmentVariable ("AYJAX_DUMP", {}).isNotEmpty()) { writeWav (juce::File ("/tmp/click_" + en + ".wav"), b, SR); writeWav (juce::File ("/tmp/clickm_" + en + ".wav"), m, SR); }
            int at = 0, atM = 0;
            const float score = clickScore (b, at), scoreM = clickScore (m, atM);
            ctx.check (allFinite (b) && allFinite (m), en + ": keine NaN/Inf");
            ctx.check (maxVoices <= 16, en + ": nie mehr als 16 Stimmen (" + juce::String (maxVoices) + ")");
            ctx.check (maxMono <= 2, en + ": Mono spielt eine Stimme (+1 beim Ausblenden) (" + juce::String (maxMono) + ")");
            ctx.check (peak (b) < 0.995f && peak (m) < 0.995f, en + ": keine Uebersteuerung");
            const float limit = engine == 0 ? 9.f : 14.f;       // PLUCK: Rausch-Anzupfen hat von Natur aus Spitzen
            ctx.check (score < limit, en + ": kein Knacken (Stehlen/Pedal/Bend/All-Off), Wert " + juce::String (score, 1) + " bei " + juce::String (at / SR, 3) + " s");
            ctx.check (scoreM < limit, en + ": kein Knacken (Mono/Legato/Glide), Wert " + juce::String (scoreM, 1) + " bei " + juce::String (atM / SR, 3) + " s");
        }

        // 3) Hänger-Suche: 2000 zufällige Noten (mit passenden Note-Offs), Pedal, Moduswechsel
        {
            auto p = makeProc (SR, 512);
            usePreset (*p, "Felt Night");
            std::mt19937 rng (5);
            std::vector<Ev> ev;
            for (int i = 0; i < 2000; ++i)
            {
                const double t = rng() % 20000 / 1000.0;
                const int note = 24 + static_cast<int> (rng() % 80);
                ev.push_back (on (SR, t, note, 0.1f + static_cast<float> (rng() % 90) / 100.f));
                ev.push_back (off (SR, t + (rng() % 800) / 1000.0, note));
            }
            for (int i = 0; i < 20; ++i) ev.push_back (cc (SR, i * 1.0 + 0.5, 64, i % 2 == 0 ? 127 : 0));
            ev.push_back (cc (SR, 20.9, 64, 0));
            int maxVoices = 0;
            auto b = render (*p, ev, SR, 50.0, 512, [&] (int pos)
            {
                maxVoices = std::max (maxVoices, p->synth.activeVoices());
                if (pos == static_cast<int> (SR * 10) / 512 * 512) set (*p, PolyMode, 1.f);
                if (pos == static_cast<int> (SR * 14) / 512 * 512) set (*p, PolyMode, 0.f);
            });
            ctx.check (allFinite (b), "Zufallsnoten: keine NaN/Inf");
            ctx.check (maxVoices <= 16, "Zufallsnoten: hoechstens 16 Stimmen");
            ctx.check (p->synth.activeVoices() == 0, "Zufallsnoten: keine Haenger am Ende (" + juce::String (p->synth.activeVoices()) + ")");
            ctx.check (dB (peak (b, b.getNumSamples() - static_cast<int> (SR))) < -100.f, "Zufallsnoten: Stille am Ende");
            ctx.check (peak (b) < 0.995f, "Zufallsnoten: Begrenzer haelt die Spitze unter 0 dBFS (" + juce::String (dB (peak (b)), 1) + " dBFS)");
        }

        // 4) Sustain-Pedal
        {
            auto p = makeProc (SR, 256);
            cleanSetup (*p, 0);
            set (*p, ABellDecay, 20.f); set (*p, ARelease, 100.f);
            int at1 = -1, at2 = -1;
            render (*p, { on (SR, 0.0, 60), cc (SR, 0.1, 64, 127), off (SR, 0.2, 60), cc (SR, 1.5, 64, 0) }, SR, 2.5, 256, [&] (int pos)
            {
                if (pos >= static_cast<int> (1.0 * SR) && at1 < 0) at1 = p->synth.activeVoices();
                if (pos >= static_cast<int> (2.2 * SR) && at2 < 0) at2 = p->synth.activeVoices();
            });
            ctx.check (at1 == 1, "Pedal haelt den Ton nach Note-Off (" + juce::String (at1) + " Stimme)");
            ctx.check (at2 == 0, "Pedal los: Ton klingt aus (" + juce::String (at2) + " Stimmen)");
        }

        // 5) Velocity: Lautstärke und Helligkeit
        {
            float rmsV[2] {}, centroid[2] {};
            int k = 0;
            for (float v : { 0.3f, 1.f })
            {
                auto p = makeProc (SR, 256);
                cleanSetup (*p, 0);
                auto b = render (*p, { on (SR, 0.0, 60, v) }, SR, 1.0, 256);
                rmsV[k] = rms (b, 0, static_cast<int> (0.5 * SR));
                int n = 0;
                const auto ps = powerSpectrum (b, -1, 0, static_cast<int> (0.4 * SR), n);
                double num = 0, den = 0;
                for (size_t i = 1; i < ps.size(); ++i) { num += ps[i] * i; den += ps[i]; }
                centroid[k] = static_cast<float> (num / den) * static_cast<float> (SR) / static_cast<float> (n);
                ++k;
            }
            ctx.check (dB (rmsV[1]) - dB (rmsV[0]) > 6.f, "Velocity wirkt auf Lautstaerke (" + juce::String (dB (rmsV[1]) - dB (rmsV[0]), 1) + " dB)");
            ctx.check (centroid[1] > centroid[0] * 1.1f, "Velocity wirkt auf Helligkeit (Schwerpunkt " + juce::String (centroid[0], 0) + " -> " + juce::String (centroid[1], 0) + " Hz)");
        }

        // 6) Pitch Bend und Mono-Glide (Frequenz gemessen)
        {
            auto p = makeProc (SR, 256);
            cleanSetup (*p, 0);
            set (*p, ABellBright, 0.f); set (*p, ABellInharm, 0.f); set (*p, ABellDecay, 20.f);
            set (*p, BendRange, 2.f);
            auto b = render (*p, { on (SR, 0.0, 69), bend (SR, 0.01, 16383) }, SR, 3.2, 256);
            const float f = measureStereo (b, static_cast<int> (0.2 * SR), 131072, midiHz (71.f));
            ctx.check (std::abs (cents (f, midiHz (71.f))) < 2.f, "Pitch Bend +2 Halbtoene: " + juce::String (f, 2) + " Hz (Soll " + juce::String (midiHz (71.f), 2) + ")");

            auto q = makeProc (SR, 256);
            cleanSetup (*q, 0);
            set (*q, ABellBright, 0.f); set (*q, ABellInharm, 0.f); set (*q, ABellDecay, 20.f);
            set (*q, PolyMode, 1.f); set (*q, Glide, 200.f); set (*q, Legato, 1.f);
            auto g = render (*q, { on (SR, 0.0, 57), on (SR, 0.5, 69) }, SR, 4.0, 256);
            const float fEnd = measureStereo (g, static_cast<int> (1.0 * SR), 131072, midiHz (69.f));
            const float fMid = peakFrequency (g, -1, static_cast<int> ((0.5 + 0.08) * SR), 2048, SR, midiHz (57.5f), midiHz (68.5f));
            ctx.check (std::abs (cents (fEnd, midiHz (69.f))) < 2.f, "Mono-Legato gleitet zum Ziel (" + juce::String (fEnd, 2) + " Hz)");
            ctx.check (fMid > midiHz (58.f) && fMid < midiHz (68.f), "Glide: mitten im Gleiten liegt die Tonhoehe dazwischen (" + juce::String (fMid, 1) + " Hz)");
            ctx.check (q->synth.activeVoices() <= 1, "Mono: nur eine Stimme");
        }
    }

    //==============================================================================
    void tuningTests (Ctx& ctx)
    {
        ctx.begin ("Stimmung (Messung per Spektrum)");
        struct Case { const char* what; int note; float tune, octave, detune; float expect; float tol; };
        const Case cases[] = {
            { "A4", 69, 0.f, 0.f, 0.f, 440.f, 1.f },
            { "A4 Tune +100 ct", 69, 100.f, 0.f, 0.f, midiHz (70.f), 1.f },
            { "A4 Tune -37 ct", 69, -37.f, 0.f, 0.f, 440.f * std::pow (2.f, -37.f / 1200.f), 1.f },
            { "A4 Oktave +1", 69, 0.f, 1.f, 0.f, 880.f, 1.f },
            { "A4 Oktave -2", 69, 0.f, -2.f, 0.f, 110.f, 1.f },
            { "A4 Detune +50 ct", 69, 0.f, 0.f, 50.f, 440.f * std::pow (2.f, 50.f / 1200.f), 1.f },
            { "E1", 28, 0.f, 0.f, 0.f, midiHz (28.f), 1.5f },
            { "C7", 96, 0.f, 0.f, 0.f, midiHz (96.f), 2.f },
            { "C8", 108, 0.f, 0.f, 0.f, midiHz (108.f), 3.f } };

        for (int engine : { 0, 1, 2, 3, 4, 5, 6, 7, 8 })
        {
            const juce::String en = engineNames()[engine];
            for (const auto& c : cases)
            {
                auto p = makeProc (SR, 512);
                cleanSetup (*p, engine);
                set (*p, ABellBright, 10.f); set (*p, ABellInharm, 0.f); set (*p, ABellDecay, 20.f);
                set (*p, APluckDecay, 15.f); set (*p, APluckDamp, 30.f);
                set (*p, APadMorph, 0.f); set (*p, APadUnison, 0.f);
                set (*p, AAirBreath, 0.f); set (*p, AAirVibrato, 0.f);
                set (*p, AKeysDecay, 40.f); set (*p, AVoxMove, 0.f); set (*p, AGrainSpread, 0.f); set (*p, AGrainDensity, 70.f); set (*p, AGrainSize, 80.f);
                set (*p, ATineDecay, 30.f);
                set (*p, ABodyKind, 1.f); set (*p, ABodyLife, 0.f);
                set (*p, ADecay, 20000.f); set (*p, ARelease, 500.f);
                set (*p, Tune, c.tune); set (*p, AOctave, c.octave); set (*p, ADetune, c.detune);
                auto b = render (*p, { on (SR, 0.0, c.note, 0.8f) }, SR, 5.8, 512);
                float cl = 0.f, cr = 0.f;
                float f = 0.f;
                if (engine == 3 || engine == 5 || engine == 6)
                {
                    // AIR (Chor), VOX (winzige Unruhe), GRAIN (viele Koerner): Schwerpunkt im Spektrum um den Grundton
                    int fft = 0;
                    const auto ps = powerSpectrum (b, -1, static_cast<int> (0.2 * SR), 262144, fft);
                    const double bin = SR / fft;
                    double num = 0.0, den = 0.0;
                    const double w = engine == 6 ? 0.06 : 0.015;      // GRAIN: Körner sind kurz, ihr Spektrum ist breiter
                    for (int i = static_cast<int> (c.expect * (1.0 - w) / bin); i <= static_cast<int> (c.expect * (1.0 + w) / bin); ++i)
                    { num += i * bin * ps[static_cast<size_t> (i)]; den += ps[static_cast<size_t> (i)]; }
                    f = static_cast<float> (num / std::max (den, 1e-30));
                }
                else f = measureStereo (b, static_cast<int> (0.2 * SR), 262144, c.expect, &cl, &cr);
                const float err = cents (f, c.expect);
                // GRAIN: jedes Korn liegt exakt auf dem Ton, aber die Wolke aus zufällig gesetzten Fenstern verschmiert die Messung
                const float tol = engine == 6 ? 5.f : c.tol;
                ctx.check (std::abs (err) < tol, en + " " + c.what + ": " + juce::String (f, 3) + " Hz, Fehler " + juce::String (err, 2)
                           + " ct (L " + juce::String (cl, 1) + " / R " + juce::String (cr, 1) + " ct)" + (engine == 6 ? " (Grenze 5 ct: Kornwolke)" : ""));
            }
        }
    }

    //==============================================================================
    void aliasingTests (Ctx& ctx)
    {
        ctx.begin ("Aliasing (hohe Noten, viel Helligkeit, viel GRIT)");

        // BELL ohne GRIT: alle Energie muss auf den erwarteten FM-Teiltönen liegen
        for (int note : { 84, 96, 102, 108 })
            for (float inharm : { 40.f, 100.f })
            {
                auto p = makeProc (SR, 512);
                cleanSetup (*p, 0);
                set (*p, ABellBright, 100.f); set (*p, ABellInharm, inharm); set (*p, ABellDecay, 8.f);
                auto b = render (*p, { on (SR, 0.0, note, 1.f) }, SR, 1.2, 512);
                const float f = midiHz (static_cast<float> (note));
                const float rM = BellEngine::modRatio (inharm * 0.01f), rT = BellEngine::tineRatio (inharm * 0.01f);
                float worst = -200.f;
                juce::String detail;
                for (int ch : { 0, 1 })
                {
                    const float fs = f * (ch == 0 ? 0.99798f : 1.00202f);
                    std::vector<float> parts;
                    for (float c : { 1.f, rT })
                        for (int kk = -80; kk <= 80; ++kk) parts.push_back (std::abs (c + static_cast<float> (kk) * rM) * fs);
                    juce::String d;
                    const float r = aliasRatioDb (b, ch, static_cast<int> (0.15 * SR), 32768, parts, &d);
                    if (r > worst) { worst = r; detail = d; }
                }
                ctx.check (worst < -65.f, "BELL Note " + juce::String (note) + " (" + juce::String (f, 0) + " Hz), Unharmonie " + juce::String (inharm, 0)
                           + " %: Fremdanteil " + juce::String (worst, 1) + " dB, " + detail);
            }

        // PAD (Sägezahn / Puls aus bandbegrenzten Tabellen) und AIR (drei Sägezähne durch Formantfilter):
        // tonale Spitzen, die es bei 192 kHz nicht gibt = Spiegelfrequenzen
        for (int engine : { 2, 3, 4, 5, 6, 7, 8 })
            for (float morph : (engine == 2 ? std::vector<float> { 50.f, 100.f } : std::vector<float> { 0.f, 100.f }))
                for (int note : { 84, 96, 103 })
                {
                    juce::AudioBuffer<float> outs[2];
                    int k = 0;
                    for (double sr : { 48000.0, 192000.0 })
                    {
                        auto p = makeProc (sr, 512);
                        cleanSetup (*p, engine);
                        set (*p, APadMorph, morph); set (*p, APadUnison, 0.f);
                        set (*p, AAirVowel, morph); set (*p, AAirBreath, 0.f); set (*p, AAirVibrato, 0.f);
                        set (*p, AKeysTone, morph); set (*p, AVoxVowel, morph); set (*p, AVoxMove, 0.f);
                        set (*p, AGrainSpread, morph); set (*p, AGrainSize, 30.f);
                        set (*p, ATineBark, morph); set (*p, ATineTone, morph);
                        set (*p, ABodyKind, 1.f); set (*p, ABodyTone, morph); set (*p, ABodyLife, 0.f);
                        set (*p, AAttack, 5.f); set (*p, ADecay, 20000.f);
                        outs[k++] = render (*p, { on (sr, 0.0, note, 1.f) }, sr, 1.0, 512);
                    }
                    float worst = -200.f;
                    juce::String detail;
                    for (int ch : { 0, 1 })
                    {
                        juce::String d;
                        const float r = extraPeaksDb (outs[0], outs[1], ch, 0.1, 0.68, &d);
                        if (r > worst) { worst = r; detail = d; }
                    }
                    static const char* knob[] = { "", "", " SHAPE ", " VOWEL ", " TONE ", " VOWEL ", " SPREAD ", " BARK+TONE ", " TONE " };
                    ctx.check (worst < -60.f, engineNames()[engine] + knob[engine] + juce::String (morph, 0) + " %, Note " + juce::String (note)
                               + " (" + juce::String (midiHz (static_cast<float> (note)), 0) + " Hz): Spiegelfrequenzen " + juce::String (worst, 1) + " dB, " + detail);
                }

        // Volles GRIT (Sättigung + Bitreduktion, 4x Oversampling)
        auto gritSetup = [] (Proc& p, int engine, float crush)
        {
            cleanSetup (p, engine);
            // BELL leise moduliert (die FM-Bandbegrenzung greift dann bei 48 und 192 kHz nicht: gleiche Spektren), PLUCK hell
            set (p, ABellBright, 0.f); set (p, ABellInharm, 0.f); set (p, ABellDecay, 8.f);
            set (p, APluckDamp, 0.f); set (p, APluckPick, 50.f); set (p, APluckDecay, 6.f);
            set (p, Out, -12.f);                 // Begrenzer bleibt aus dem Spiel
            set (p, TapeOn, 1.f);
            set (p, TapeDrive, 100.f); set (p, TapeCrush, crush); set (p, TapeTone, 0.f); set (p, TapeNoise, 0.f);
        };

        // BELL: Vergleich mit einer Referenz bei 192 kHz (tonale Spitzen, die es dort nicht gibt = Spiegelfrequenzen)
        for (int note : { 84, 96, 100 })
        {
            juce::AudioBuffer<float> outs[2];
            int k = 0;
            for (double sr : { 48000.0, 192000.0 })
            {
                auto p = makeProc (sr, 512);
                gritSetup (*p, 0, 60.f);
                outs[k++] = render (*p, { on (sr, 0.0, note, 1.f) }, sr, 1.0, 512);
            }
            float worst = -200.f;
            juce::String detail;
            for (int ch : { 0, 1 })
            {
                juce::String d;
                const float r = extraPeaksDb (outs[0], outs[1], ch, 0.1, 0.68, &d);
                if (r > worst) { worst = r; detail = d; }
            }
            ctx.check (worst < -60.f, "BELL + GRIT voll, Note " + juce::String (note) + " (" + juce::String (midiHz (static_cast<float> (note)), 0) + " Hz): Spiegelfrequenzen "
                       + juce::String (worst, 1) + " dB, " + detail);
        }

        // Tape-Stufe allein: ihre Spiegelfrequenzen gegen eine ideale Referenz (gleiche Kennlinie mit 16x FIR-Oversampling).
        // Eingang = sauberer Ton (PLUCK hell und BELL), so zählen nur Fehler der Tape-Stufe, nicht die Physik der Saite.
        for (int engine : { 1, 0 })
            for (float crush : { 0.f, 0.6f })
                for (int note : { 84, 96, 103 })
                {
                    auto p = makeProc (SR, 512);
                    gritSetup (*p, engine, 0.f);
                    set (*p, TapeOn, 0.f);
                    set (*p, ABellBright, 60.f); set (*p, ABellInharm, 40.f);
                    auto clean = render (*p, { on (SR, 0.0, note, 1.f) }, SR, 1.0, 512);
                    clean.applyGain (0.25f / std::max (1.0e-6f, peak (clean)));        // Bezugspegel der Tape-Stufe

                    auto test = clean;
                    {
                        dsp::TapeStage tape;
                        tape.prepare (static_cast<float> (SR), 32);
                        dsp::TapeStage::Params tp; tp.drive = 1.f; tp.crush = crush;
                        tape.setParams (tp, 1);
                        for (int pos = 0; pos < test.getNumSamples(); pos += 32)
                        {
                            const int len = std::min (32, test.getNumSamples() - pos);
                            tape.process (test.getWritePointer (0) + pos, test.getWritePointer (1) + pos, len);
                        }
                    }
                    auto ref = clean;
                    {
                        juce::dsp::Oversampling<float> os (2, 4, juce::dsp::Oversampling<float>::filterHalfBandFIREquiripple, true, false);
                        os.initProcessing (static_cast<size_t> (ref.getNumSamples()));
                        juce::dsp::AudioBlock<float> blk (ref);
                        auto up = os.processSamplesUp (blk);
                        for (size_t c = 0; c < up.getNumChannels(); ++c)
                            for (size_t i = 0; i < up.getNumSamples(); ++i)
                                up.setSample (static_cast<int> (c), static_cast<int> (i), dsp::TapeStage::shape (up.getSample (static_cast<int> (c), static_cast<int> (i)), 1.f, crush));
                        os.processSamplesDown (blk);
                    }
                    float worst = -200.f;
                    juce::String detail;
                    for (int ch : { 0, 1 })
                    {
                        juce::String d;
                        const float r = extraPeaksDb (test, ref, ch, 0.1, 0.68, &d, SR);
                        if (r > worst) { worst = r; detail = d; }
                    }
                    const float limit = crush > 0.f ? -45.f : -60.f;
                    ctx.check (worst < limit, "TAPE (GRIT voll" + juce::String (crush > 0.f ? " + CRUSH" : "") + ") mit " + juce::String (engine == 0 ? "BELL" : "PLUCK")
                               + " Note " + juce::String (note) + ": Spiegelfrequenzen " + juce::String (worst, 1) + " dB, " + detail);
                }
    }

    //==============================================================================
    void fuzzTests (Ctx& ctx)
    {
        ctx.begin ("Parameter: Extremwerte und Zufall");
        std::mt19937 rng (77);
        std::uniform_real_distribution<float> uni (0.f, 1.f);

        auto randomNotes = [&] (double seconds)
        {
            std::vector<Ev> ev;
            for (int i = 0; i < static_cast<int> (seconds * 12); ++i)
            {
                const double t = uni (rng) * seconds;
                const int note = static_cast<int> (uni (rng) * 127.f);
                ev.push_back (on (SR, t, note, 0.05f + 0.95f * uni (rng)));
                ev.push_back (off (SR, t + uni (rng) * 1.5, note));
                if (uni (rng) < 0.1f) ev.push_back (bend (SR, t, static_cast<int> (uni (rng) * 16383.f)));
                if (uni (rng) < 0.05f) ev.push_back (cc (SR, t, 1, static_cast<int> (uni (rng) * 127.f)));
                if (uni (rng) < 0.05f) ev.push_back (cc (SR, t, 64, uni (rng) < 0.5f ? 0 : 127));
            }
            return ev;
        };

        // alle Parameter auf Minimum, dann auf Maximum
        for (int extreme : { 0, 1 })
        {
            auto p = makeProc (SR, 256);
            for (const auto& d : defs()) set (*p, d.index, extreme == 0 ? d.min : d.max);
            set (*p, Out, 0.f);
            auto b = render (*p, randomNotes (6.0), SR, 8.0, 256);
            ctx.check (allFinite (b), juce::String (extreme == 0 ? "Minimum" : "Maximum") + ": keine NaN/Inf");
            ctx.check (peak (b) < 0.995f, juce::String (extreme == 0 ? "Minimum" : "Maximum") + ": keine Uebersteuerung (" + juce::String (dB (peak (b)), 1) + " dBFS)");
        }

        // Zufall: alle Parameter jeden Block neu, viele Blöcke
        for (int engine : { 0, 1 })
        {
            auto p = makeProc (SR, 256);
            set (*p, AEngine, static_cast<float> (engine));
            int blocks = 0;
            auto b = render (*p, randomNotes (20.0), SR, 20.0, 256, [&] (int)
            {
                if (++blocks % 3 != 0) return;
                for (const auto& d : defs())
                    if (uni (rng) < 0.3f && d.index != AEngine) set (*p, d.index, d.min + (d.max - d.min) * uni (rng));
            });
            const juce::String en = engine == 0 ? "BELL" : "PLUCK";
            ctx.check (allFinite (b), en + " Zufall (" + juce::String (blocks) + " Bloecke): keine NaN/Inf");
            ctx.check (peak (b) < 0.995f, en + " Zufall: keine Uebersteuerung (" + juce::String (dB (peak (b)), 1) + " dBFS)");
            // Gleichanteil / Dauerrauschen: der Mittelwert bleibt klein
            double mean = 0.0;
            for (int i = 0; i < b.getNumSamples(); ++i) mean += b.getSample (0, i);
            mean /= b.getNumSamples();
            ctx.check (std::abs (mean) < 0.01, en + " Zufall: kein Gleichanteil (" + juce::String (mean, 5) + ")");
        }

        // Makros ganz durchfahren, während Noten klingen
        {
            auto p = makeProc (SR, 128);
            usePreset (*p, "Felt Night");
            int blocks = 0;
            auto b = render (*p, randomNotes (8.0), SR, 8.0, 128, [&] (int)
            {
                ++blocks;
                for (int m = 0; m < 4; ++m) set (*p, Mood + m, 50.f + 50.f * std::sin (static_cast<float> (blocks) * (0.01f + 0.007f * static_cast<float> (m))));
            });
            ctx.check (allFinite (b) && peak (b) < 0.995f, "Makros durchfahren: sauber (" + juce::String (dB (peak (b)), 1) + " dBFS)");
        }
    }

    //==============================================================================
    void blockAndRateTests (Ctx& ctx)
    {
        ctx.begin ("Puffergroessen und Sample-Rates");
        for (double sr : { 44100.0, 48000.0, 96000.0, 192000.0 })
        {
            float refRms = -1.f;
            for (int block : { 512, 1, 7, 64, 4096 })
            {
                auto p = makeProc (sr, block);
                usePreset (*p, "Night Organ");
                double len = 0.0;
                auto ev = darkPhrase (sr, len);
                const double secs = sr > 100000.0 && block == 1 ? 1.5 : 2.5;
                auto b = render (*p, ev, sr, secs, block);
                const float r = rms (b);
                if (refRms < 0.f) refRms = r;
                const bool ok = allFinite (b) && peak (b) < 0.995f && r > 1.0e-3f && std::abs (dB (r) - dB (refRms)) < (secs < 2.0 ? 3.f : 0.5f);
                ctx.check (ok, juce::String (sr / 1000.0, 1) + " kHz, Block " + juce::String (block) + ": RMS " + juce::String (dB (r), 2) + " dBFS (Bezug "
                           + juce::String (dB (refRms), 2) + ")");
            }
        }

        // Wechsel mitten im Betrieb: Sample-Rate und Blockgröße ändern, während Noten klingen
        {
            auto p = makeProc (48000.0, 256);
            usePreset (*p, "Felt Night");
            juce::MidiBuffer midi;
            bool ok = true;
            float pk = 0.f;
            const double rates[] = { 48000.0, 44100.0, 192000.0, 96000.0, 48000.0 };
            const int blocks[] = { 256, 4096, 1, 333, 64 };
            for (int stage = 0; stage < 5; ++stage)
            {
                p->prepareToPlay (rates[stage], blocks[stage]);
                for (int i = 0; i < 200; ++i)
                {
                    midi.clear();
                    if (i % 40 == 0) midi.addEvent (juce::MidiMessage::noteOn (1, 48 + (i / 40) * 5 + stage, 0.8f), 0);
                    if (i % 40 == 30) midi.addEvent (juce::MidiMessage::noteOff (1, 48 + (i / 40) * 5 + stage), 0);
                    juce::AudioBuffer<float> b (2, blocks[stage]);
                    b.clear();
                    p->processBlock (b, midi);
                    ok = ok && allFinite (b);
                    pk = std::max (pk, peak (b));
                }
            }
            ctx.check (ok && pk < 0.995f, "Wechsel von Rate und Blockgroesse im Betrieb: kein Absturz, sauber");
        }

        // Mono-Ausgang
        {
            auto p = makeProc (48000.0, 512, 1);
            usePreset (*p, "Felt Night");
            double len = 0.0;
            auto b = render (*p, darkPhrase (48000.0, len), 48000.0, 3.0, 512);
            ctx.check (allFinite (b) && rms (b) > 1.0e-3f && peak (b) < 0.995f, "Mono-Ausgang funktioniert");
        }
    }

    //==============================================================================
    void cpuTests (Ctx& ctx)
    {
        ctx.begin ("Rechenzeit (48 kHz, 512 Proben, alle Effekte an)");
        const double sr = 48000.0;
        const int block = 512;
        const double blockSeconds = block / sr;

        for (const auto& cat : PresetLibrary::categories())
        {
            double worstPct[2] = { 0.0, 0.0 };
            juce::String worstName[2];
            for (int i = 0; i < PresetLibrary::factory().size(); ++i)
            {
                if (PresetLibrary::factory().getReference (i).category != cat) continue;
                for (int vi = 0; vi < 2; ++vi)
                {
                    const int voices = vi == 0 ? 8 : 16;
                    auto p = makeProc (sr, block);
                    p->applyFactoryPreset (i);
                    // Stimmen gehalten und regelmäßig neu angeschlagen (Plucks/Bells klingen sonst aus und schlafen)
                    juce::AudioBuffer<float> b (2, block);
                    juce::MidiBuffer midi;
                    double total = 0.0;
                    int counted = 0;
                    for (int r = 0; r < 700; ++r)
                    {
                        midi.clear();
                        if (r % 40 == 0)
                            for (int v = 0; v < voices; ++v) midi.addEvent (juce::MidiMessage::noteOn (1, 40 + v * 3, 0.8f), v);
                        const auto t0 = juce::Time::getHighResolutionTicks();
                        p->processBlock (b, midi);
                        const double s = juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - t0);
                        if (r >= 50) { total += s; ++counted; }
                    }
                    const double pct = 100.0 * (total / counted) / blockSeconds;
                    if (pct > worstPct[vi]) { worstPct[vi] = pct; worstName[vi] = PresetLibrary::factory().getReference (i).name; }
                }
            }
            ctx.info (cat.paddedRight (' ', 8) + " 8 Stimmen: " + juce::String (worstPct[0], 2) + " % (" + worstName[0] + "),  16 Stimmen: "
                      + juce::String (worstPct[1], 2) + " % (" + worstName[1] + ")");
            ctx.check (worstPct[0] < 5.0, cat + ": 8 Stimmen unter 5 % eines Kerns (" + juce::String (worstPct[0], 2) + " %)");
            ctx.check (worstPct[1] < 10.0, cat + ": 16 Stimmen unter 10 % eines Kerns (" + juce::String (worstPct[1], 2) + " %)");
        }
    }
}
