#pragma once

#include <array>
#include "Engine.h"
#include "dsp/DspUtil.h"

// BODY - akustische Instrumente mit Korpus, ohne Samples: NYLON (gezupft), CELLO (gestrichen), REED (Rohrblatt), HORN (weiches Blech).
//
// Jeder Teilton ist ein eigener Schwinger (bis 64). Sein Pegel entsteht in zwei Schritten:
//   1. Anregung: gezupfte Saite (Zupfstelle, Fingerkuppe, frequenzabhängiges Ausklingen in zwei Phasen), Bogen (Säge mit
//      Bogenstelle), Rohrblatt (ungerade Teiltöne stärker) oder Lippen (je mehr Druck, desto mehr hohe Teiltöne).
//   2. Korpus: viele Eigenresonanzen, links und rechts etwas verschieden. Der Korpus steht fest, die Teiltöne wandern beim
//      Vibrato darüber: jeder wird einzeln lauter und leiser. Das macht den Unterschied zwischen "Säge mit LFO" und einem Instrument.
// Dazu kleine, zufällige Unruhe je Teilton, verzögertes Vibrato, Anschleifen des Tons und sehr leises Bogen-/Atemgeräusch.
// LIFE = 0: völlig ruhig und exakt gestimmt.
//
// Reine Sinus-Summe: Teiltöne nahe der halben Abtastrate werden ausgeblendet, Spiegelfrequenzen gibt es nicht.
namespace ayx
{
    class BodyEngine final : public Engine
    {
    public:
        enum Kind { Nylon = 0, Cello, Reed, Horn, NumKinds };

        BodyEngine();
        void prepare (float sampleRate) override;
        void reset() override;
        void start (float freqHz, float velocity, const EngineParams&, bool legato) override;
        void release() override { held = false; }
        void render (float* l, float* r, int n, float freqHz, const EngineParams&) noexcept override;
        bool silent() const noexcept override { return quiet; }

        // Korpus-Verstärkung (linear) bei einer Frequenz - auch für das Bild auf der Karte und Tests
        static float bodyGain (int kind, int channel, float hz) noexcept;

    private:
        static constexpr int maxPartials = 64;     // Vielfaches von 8 (Rechenbahnen)
        using Bank = std::array<float, maxPartials>;

        void setRotation (float freqHz) noexcept;
        void updateAmps (float freqHz, float dt, const EngineParams&, bool snap) noexcept;

        float sr = 48000.f;
        int kind = Nylon, count = 8, active = 8;    // active: so viele Teiltöne sind gerade hörbar (Rest wird nicht gerechnet)
        float mulDt = 0.f; bool mulHeld = false;
        int ampLeft = 0;                           // so viele Proben gelten die Pegel-Schritte noch
        bool held = false, quiet = true, fresh = true;

        alignas (32) Bank re {}, im {}, cr {}, ci {}, ampL {}, ampR {}, stepL {}, stepR {};
        Bank logK {}, jit {}, jitTo {}, pluckFast {}, pluckSlow {}, decFast {}, decSlow {}, mulFast {}, mulSlow {};
        float lastFreq = 0.f, age = 0.f, vel = 1.f, press = 0.f, vibPhase = 0.f, vibRate = 5.3f, scoop = 0.f, wander = 0.f, wanderTo = 0.f;
        float pickPos = 0.17f, jitClock = 0.f;
        float lean = 0.f;                          // jeder Spieler stimmt minimal anders (Cent, mal LIFE)

        // Korpus-Schlag (NYLON): drei tiefe Eigenschwingungen des Holzes
        std::array<float, 3> tRe {}, tIm {}, tCr {}, tCi {};
        // Geräusch (Bogen, Atem, Finger)
        float nLp1 = 0.f, nLp2 = 0.f, nHp = 0.f, nGain = 0.f, nBurst = 0.f, nBurstCoef = 0.f;
        dsp::Rng rng { 0x51ab37d9u };
    };
}
