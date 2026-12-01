#pragma once

#include <memory>
#include <juce_dsp/juce_dsp.h>
#include "DspUtil.h"

// Sättigung mit 2x-Oversampling (polyphase IIR-Halbband: sehr wenig Latenz), damit keine hörbaren Spiegelfrequenzen entstehen.
// Kennlinien: weich (tanh), asymmetrisch (geradzahlige Obertöne, warm), hart (Funkgerät, mit weichem Knie).
// Ausgang wird auf etwa gleichen Pegel nachgeführt, DC wird entfernt.
namespace ayx::dsp
{
    enum class SatMode { Soft, Asym, Hard };

    class Saturator
    {
    public:
        void prepare (float sampleRate, int maxBlock)
        {
            sr = sampleRate;
            os = std::make_unique<juce::dsp::Oversampling<float>> (2, 1, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, false, false);
            os->initProcessing (static_cast<size_t> (maxBlock));
            dcL.prepare (sr); dcR.prepare (sr);
            driveS.reset (1.f); mixS.reset (0.f); biasS.reset (0.f);
            reset();
        }

        void reset() noexcept
        {
            if (os != nullptr) os->reset();
            dcL.reset(); dcR.reset();
            driveS.reset (driveS.target); mixS.reset (mixS.target); biasS.reset (biasS.target);
        }

        float latency() const noexcept { return os != nullptr ? os->getLatencyInSamples() : 0.f; }

        void setMode (SatMode m) noexcept { mode = m; }

        // driveDb 0..36, mix 0..1, bias 0..1 (nur Asym)
        void setParams (float driveDb, float mix, float bias, int rampSamples) noexcept
        {
            driveS.set (dbToGain (driveDb), rampSamples * 2);
            mixS.set (mix, rampSamples * 2);
            biasS.set (bias, rampSamples * 2);
        }

        void process (float* l, float* r, int n) noexcept
        {
            float* chans[2] = { l, r };
            juce::dsp::AudioBlock<float> block (chans, 2, static_cast<size_t> (n));
            auto up = os->processSamplesUp (block);

            float* ul = up.getChannelPointer (0);
            float* ur = up.getChannelPointer (1);
            const int un = static_cast<int> (up.getNumSamples());

            for (int i = 0; i < un; ++i)
            {
                const float drive = driveS.next(), mix = mixS.next(), bias = biasS.next();
                ul[i] = shape (ul[i], drive, mix, bias);
                ur[i] = shape (ur[i], drive, mix, bias);
            }

            os->processSamplesDown (block);

            if (mode == SatMode::Asym)
                for (int i = 0; i < n; ++i) { l[i] = dcL.process (l[i]); r[i] = dcR.process (r[i]); }
        }

    private:
        float shape (float x, float drive, float mix, float bias) const noexcept
        {
            float y = 0.f;
            const float comp = 1.f / std::max (1.f, std::sqrt (drive));     // Pegel ungefähr halten

            switch (mode)
            {
                case SatMode::Soft:
                    y = fastTanh (x * drive) * comp;
                    break;
                case SatMode::Asym:
                {
                    const float b = 0.35f * bias;
                    y = (fastTanh (x * drive + b) - fastTanh (b)) * comp;
                    break;
                }
                case SatMode::Hard:
                {
                    const float v = x * drive;
                    const float a = std::abs (v);
                    const float knee = 0.8f;
                    float m = a;
                    if (a > knee) m = knee + (1.f - knee) * fastTanh ((a - knee) / (1.f - knee));
                    y = std::copysign (std::min (m, 1.f), v) * comp * 1.1f;
                    break;
                }
            }
            return x + (y - x) * mix;
        }

        float sr = 48000.f;
        SatMode mode = SatMode::Soft;
        std::unique_ptr<juce::dsp::Oversampling<float>> os;
        DcBlocker dcL, dcR;
        Interp driveS, mixS, biasS;
    };
}
