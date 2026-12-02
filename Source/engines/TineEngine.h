#pragma once

#include <array>
#include "Engine.h"
#include "dsp/DspUtil.h"

// TINE - E-Piano mit angeschlagenen Stimmzungen, ohne Samples (physikalisch angelehntes Modell).
//
// Der Hammer schlägt eine kurze Metallzunge an. Ihre Bewegung x(t) besteht aus zwei Anteilen auf dem Grundton:
// einem schnell abklingenden (die Zunge allein) und einem langen (Zunge + Klangstab schwingen gemeinsam).
// Ein elektromagnetischer Tonabnehmer sitzt knapp neben der Zungenspitze. Seine Spannung ist die Ableitung des
// Magnetflusses, und der Fluss hängt NICHTLINEAR vom Abstand ab:  p(x) = 1 / ((x - a)^2 + 1),  y = d/dt p(x).
// Leise gespielt arbeitet der Tonabnehmer fast linear (runder, glockiger Sinus), hart gespielt schwingt die Zunge
// weit in den gekrümmten Bereich -> gerade und ungerade Obertöne: das typische "Bellen" (BARK).
// Dazu die hohen Biegeschwingungen der Zunge (Verhältnis 6.27 und 17.55, sehr kurz) als glasiges "Ping" (TONE),
// ein kurzes Hammergeräusch und ein Filzdämpfer beim Loslassen.
//
// Alle Schwinger sind gedämpfte komplexe Oszillatoren. Die Nichtlinearität ist glatt (rationale Funktion), ihre
// Obertöne fallen geometrisch ab; die Auslenkung wird für hohe Töne begrenzt, damit keine Spiegelfrequenzen entstehen.
namespace ayx
{
    class TineEngine final : public Engine
    {
    public:
        void prepare (float sampleRate) override;
        void reset() override;
        void start (float freqHz, float velocity, const EngineParams&, bool legato) override;
        void release() override;
        void render (float* l, float* r, int n, float freqHz, const EngineParams&) noexcept override;
        bool silent() const noexcept override { return quiet; }

        // Tonabnehmer (für Tests und das Bild auf der Karte)
        static float pickup (float x, float offset) noexcept { const float u = x - offset; return 1.f / (u * u + 1.f); }
        // Auslenkung und Versatz für Anschlag, BARK und Tonhöhe
        static float driveFor (float vel, float bark, float freqHz) noexcept;
        static float offsetFor (float bark) noexcept { return 1.0f - 0.35f * bark; }

    private:
        static constexpr int numOsc = 4;      // 0 = Zunge (kurz), 1 = Zunge + Klangstab (lang), 2/3 = Biegeschwingungen
        void setRotation (float freqHz) noexcept;

        float sr = 48000.f;
        float baseFreq = 440.f, lastFreq = 0.f;
        std::array<float, numOsc> re {}, im {}, rad {}, ratio {}, cr {}, ci {}, relRad {};
        int nOsc = 2;
        float offset = 0.6f, outGain = 1.f, prevP = 0.f, panL = 1.f, panR = 1.f, startLevel = 1.f;
        bool damped = false, quiet = true;
        int quietCheck = 0;

        dsp::Rng rng { 0x2545f491u };
        float noiseEnv = 0.f, noiseCoef = 0.f, noiseLp = 0.f, noiseA = 0.f;
    };
}
