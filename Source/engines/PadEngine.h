#pragma once

#include <array>
#include <memory>
#include "Engine.h"
#include "dsp/DspUtil.h"
#include "dsp/WaveBank.h"

// PAD - breite, langsame Flächen.
// Wellenform stufenlos: Sinus -> Säge -> Rechteck (MORPH), aus bandbegrenzten Tabellen (keine Spiegelfrequenzen).
// Unisono mit 1..7 Stimmen (UNISON): Verstimmung und Stereo-Verteilung wachsen mit, Lautstärke bleibt gleich.
// Dazu leises Rauschen für Luft. Den langsamen Filter macht der Layer (Filter-Hüllkurve).
namespace ayx
{
    class PadEngine final : public Engine
    {
    public:
        static constexpr int maxUnison = 7;

        void prepare (float sampleRate) override;
        void reset() override;
        void start (float freqHz, float velocity, const EngineParams&, bool legato) override;
        void render (float* l, float* r, int n, float freqHz, const EngineParams&) noexcept override;
        bool silent() const noexcept override { return false; }       // klingt, solange die Hüllkurve es will

        static int unisonCount (float unison) noexcept { return 1 + static_cast<int> (std::round (dsp::clamp01 (unison) * 6.f)); }

    private:
        float sr = 48000.f;
        std::shared_ptr<const dsp::WaveBank> bank;
        std::array<float, maxUnison> phase {};
        dsp::Rng rng { 0x51a7e3u };
        dsp::Rng noise { 0x77aa11u };
        float noiseLp = 0.f;
    };
}
