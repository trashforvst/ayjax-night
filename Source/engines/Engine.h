#pragma once

#include <memory>

// Gemeinsame Schnittstelle aller Klangerzeuger ("Engines").
// Eine neue Engine = eine neue Datei, die von Engine erbt, plus ein Eintrag in EngineRegistry.cpp (hinten anhängen).
//
// Jede Stimme besitzt von jeder Engine eine eigene Instanz (in prepare() angelegt, danach keine Speicheranforderung).
// Die Engine erzeugt den rohen Klang (stereo); Filter, Hüllkurven, Pegel und Pan macht die Stimme.
namespace ayx
{
    enum class EngineType : int { Bell = 0, Pluck = 1, Pad = 2, Air = 3, Keys = 4, Vox = 5, Grain = 6, Tine = 7, Body = 8, NumTypes };

    // Werte, die die Engines lesen (bereits geglättet, echte Einheiten bzw. 0..1)
    struct EngineParams
    {
        // BELL
        float bellBright = 0.5f;      // 0..1
        float bellDecay = 3.f;        // s
        float bellInharm = 0.4f;      // 0..1
        // PLUCK
        float pluckDamp = 0.4f;       // 0..1
        float pluckPick = 0.3f;       // 0..1
        float pluckDecay = 2.5f;      // s
        // PAD
        float padMorph = 0.35f;       // 0..1
        float padUnison = 0.45f;      // 0..1
        // AIR
        float airVowel = 0.3f;        // 0..1
        float airBreath = 0.3f;       // 0..1
        float airVibrato = 0.25f;     // 0..1
        // KEYS
        float keysTone = 0.45f;       // 0..1
        float keysDecay = 12.f;       // s (Grundton, mittlere Lage)
        float keysWarm = 0.25f;       // 0..1
        // VOX
        float voxVowel = 0.f;         // 0..1 (AH EH EE OH OO)
        float voxFormant = 0.5f;      // 0..1 (0.5 = neutral)
        float voxMove = 0.35f;        // 0..1
        // GRAIN
        float grainDensity = 0.5f;    // 0..1
        float grainSize = 0.55f;      // 0..1
        float grainSpread = 0.35f;    // 0..1
        // TINE
        float tineTone = 0.45f;       // 0..1
        float tineBark = 0.35f;       // 0..1
        float tineDecay = 6.f;        // s (mittlere Lage)
        // BODY
        int bodyKind = 0;             // 0 NYLON, 1 CELLO, 2 REED, 3 HORN
        float bodyTone = 0.4f;        // 0..1
        float bodyLife = 0.5f;        // 0..1
        // für alle
        float velBright = 0.f;        // 0..1: Zusatz-Helligkeit durch Anschlagstärke (schon mit VEL gewichtet)
    };

    class Engine
    {
    public:
        virtual ~Engine() = default;

        virtual void prepare (float sampleRate) = 0;
        virtual void reset() = 0;

        // Neuer Ton. legato = true: der Ton klingt schon (Mono-Neuanschlag) - weich weitermachen, keine Phase zurücksetzen.
        virtual void start (float freqHz, float velocity, const EngineParams&, bool legato) = 0;

        // Ton loslassen (z. B. Saite abdämpfen). Die Lautstärke-Hüllkurve der Stimme läuft unabhängig davon.
        virtual void release() {}

        // n Proben (n <= 64) nach l/r SCHREIBEN. freqHz darf sich von Abschnitt zu Abschnitt ändern (Glide, Bend, Drift).
        virtual void render (float* l, float* r, int n, float freqHz, const EngineParams&) noexcept = 0;

        // true, wenn die Engine von selbst verklungen ist (die Stimme kann schlafen gehen)
        virtual bool silent() const noexcept = 0;
    };

    std::unique_ptr<Engine> makeEngine (EngineType);
}
