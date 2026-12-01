#pragma once

#include <array>
#include <vector>
#include "Engine.h"
#include "dsp/DspUtil.h"

// PLUCK - gezupfte, weiche Saite (Gitarre/Harfe/Kalimba-Charakter) nach Karplus-Strong ("digitale Saite"):
//
//   Anzupf-Impuls (gefiltertes Rauschen + weicher Puls, Kammfilter = Anzupf-Position)
//     -> Verzögerungsleitung (eine Periode) -> Allpass (Feinstimmung, Bruchteile einer Probe)
//     -> Tiefpass (Dämpfung: Höhen klingen schneller aus) -> Rückkopplung (Ausklingzeit)
//
// Stimmung exakt: Die Laufzeit von Tiefpass und Allpass bei der Grundfrequenz wird herausgerechnet.
// Zwei Saiten (links/rechts), minimal verstimmt und mit eigenem Anzupf-Rauschen, geben Breite.
namespace ayx
{
    class PluckEngine final : public Engine
    {
    public:
        void prepare (float sampleRate) override;
        void reset() override;
        void start (float freqHz, float velocity, const EngineParams&, bool legato) override;
        void render (float* l, float* r, int n, float freqHz, const EngineParams&) noexcept override;
        bool silent() const noexcept override;

    private:
        struct String
        {
            std::vector<float> buf, exc;
            int mask = 0, w = 0, m = 1;
            float eta = 0.f, apX1 = 0.f, apY1 = 0.f, lpZ = 0.f, lpA = 0.3f, g = 0.99f;
            float detune = 1.f;
            dsp::DcBlocker dc;
        };

        void tune (String&, float freqHz, const EngineParams&) noexcept;
        void makeExcitation (String&, int len, const EngineParams&, std::uint32_t seed) noexcept;

        float sr = 48000.f, vel = 1.f;
        std::array<String, 2> strings;
        int excLen = 0, excPos = 0;
        float lastF = -1.f, lastDamp = -1.f, lastDecay = -1.f;
        float level = 0.f;
        int quietSamples = 0;
        std::vector<float> work;            // Anzupf-Impuls bei 48 kHz (Entwurf)
    };
}
