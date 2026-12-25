// BODY-Engine: vier Instrumente mit Korpus (NYLON, CELLO, REED, HORN)
#include "TestUtil.h"
#include "engines/BodyEngine.h"

using namespace ayx;
using namespace ayx::params;

namespace test
{
    namespace
    {
        constexpr double SR = 48000.0;
        const char* const kindName[] = { "NYLON", "CELLO", "REED", "HORN" };

        std::unique_ptr<Proc> bodyProc (int kind, float life, float tone = 40.f)
        {
            auto p = makeProc (SR, 512);
            for (int f : { TapeOn, ChoOn, DlyOn, RevOn, WobOn, BOn }) set (*p, f, 0.f);
            for (int f : { DriftPitch, DriftCutoff, DriftPan, Humanize, AtmosType, WarpType, VibDepth }) set (*p, f, 0.f);
            set (*p, AOn, 1.f); set (*p, AEngine, 8.f); set (*p, ABodyKind, static_cast<float> (kind));
            set (*p, ABodyLife, life); set (*p, ABodyTone, tone);
            set (*p, ACutoff, 20000.f); set (*p, AFenvAmt, 0.f); set (*p, AReso, 0.f); set (*p, ALevel, 0.f);
            set (*p, AAttack, 2.f); set (*p, ADecay, 20000.f); set (*p, ASustain, 100.f); set (*p, ARelease, 300.f); set (*p, AOctave, 0.f);
            return p;
        }

        // Tonhöhe des Grundtons in Cent gegen den Sollwert (parabolisch genau genug für die Prüfung)
        float centsOff (const juce::AudioBuffer<float>& b, int start, int len, float hz)
        {
            int fft = 0;
            const auto ps = powerSpectrum (b, -1, start, len, fft);
            const double bin = SR / fft;
            int best = 1;
            for (int i = static_cast<int> (hz * 0.94 / bin); i <= static_cast<int> (hz * 1.06 / bin); ++i)
                if (ps[static_cast<size_t> (i)] > ps[static_cast<size_t> (best)]) best = i;
            const auto at = [&ps] (int i) { return std::log (static_cast<double> (ps[static_cast<size_t> (i)]) + 1.0e-30); };
            const double d = 0.5 * (at (best - 1) - at (best + 1)) / (at (best - 1) - 2.0 * at (best) + at (best + 1));
            return static_cast<float> (1200.0 * std::log2 ((best + d) * bin / hz));
        }
    }

    void bodyTests (Ctx& ctx)
    {
        ctx.begin ("BODY: vier Instrumente mit Korpus");
        for (int k = 0; k < BodyEngine::NumKinds; ++k)
        {
            const juce::String nm (kindName[k]);
            {
                auto p = bodyProc (k, 0.f);
                float worst = 0.f;
                for (int note : { 45, 57, 69 })
                {
                    const float hz = 440.f * std::exp2 (static_cast<float> (note - 69) / 12.f);
                    const auto b = render (*p, { on (SR, 0.0, note), off (SR, 2.0, note) }, SR, 3.5, 512);
                    worst = std::max (worst, std::abs (centsOff (b, 9600, 65536, hz)));
                }
                ctx.check (worst < 1.f, nm + ": LIFE 0 genau gestimmt (groesste Abweichung " + juce::String (worst, 2) + " ct)");
            }
            {
                // chromatisch gleichmäßig: der Korpus darf keinen Ton verschlucken
                auto p = bodyProc (k, 50.f);
                float lastDb = 0.f, jump = 0.f, lo = 99.f, hi = -99.f;
                for (int note = 45; note <= 76; ++note)
                {
                    const auto b = render (*p, { on (SR, 0.0, note), off (SR, 0.6, note) }, SR, 1.6, 512);
                    const float d = dB (rms (b, 2400, 24000));
                    if (note > 45) jump = std::max (jump, std::abs (d - lastDb));
                    lastDb = d; lo = std::min (lo, d); hi = std::max (hi, d);
                }
                ctx.check (jump < 6.f && hi - lo < 12.f, nm + ": A2-E5 gleichmaessig (groesster Sprung " + juce::String (jump, 1) + " dB, Spanne " + juce::String (hi - lo, 1) + " dB)");
            }
            {
                auto p = bodyProc (k, 60.f);
                const auto b = render (*p, { on (SR, 0.0, 57, 1.f), off (SR, 1.0, 57) }, SR, 4.0, 512);
                ctx.check (allFinite (b) && peak (b) < 1.f && peak (b) > 0.02f, nm + ": klingt, Spitze " + juce::String (dB (peak (b)), 1) + " dB");
                ctx.check (peak (b, static_cast<int> (3.0 * SR)) < 1.0e-4f && p->synth.voicesPlaying.load() == 0, nm + ": nach dem Loslassen still, Stimme frei");
            }
        }
        {
            // NYLON klingt aus, die anderen halten den Ton
            auto held = [] (int k)
            {
                auto p = bodyProc (k, 30.f);
                const auto b = render (*p, { on (SR, 0.0, 57) }, SR, 3.0, 512);
                return dB (rms (b, static_cast<int> (0.4 * SR), 9600)) - dB (rms (b, static_cast<int> (2.7 * SR), 9600));
            };
            const float ny = held (0), ce = held (1), re = held (2), ho = held (3);
            ctx.check (ny > 10.f && std::abs (ce) < 3.f && std::abs (re) < 3.f && std::abs (ho) < 3.f,
                       "NYLON klingt aus (" + juce::String (ny, 1) + " dB), CELLO/REED/HORN halten (" + juce::String (ce, 1) + " / " + juce::String (re, 1) + " / " + juce::String (ho, 1) + " dB)");
        }
        {
            // Zwei Hörner im Einklang löschen sich nicht aus
            auto level = [] (bool two)
            {
                auto p = bodyProc (3, 55.f);
                if (two)
                {
                    for (int q = 0; q < LayerStride; ++q) set (*p, lp (1, AEngine + q), p->getParamReal (AEngine + q));
                }
                float lo = 99.f;
                for (int note = 48; note < 72; note += 3)
                {
                    const auto b = render (*p, { on (SR, 0.0, note), off (SR, 1.0, note) }, SR, 2.2, 512);
                    lo = std::min (lo, dB (rms (b, 4800, 40000)));
                }
                return lo;
            };
            const float one = level (false), both = level (true);
            ctx.check (both > one, "HORN: zwei Spieler sind lauter als einer (" + juce::String (one, 1) + " -> " + juce::String (both, 1) + " dB)");
        }
    }
}
