#pragma once

#include <vector>
#include <juce_audio_processors/juce_audio_processors.h>

// Alle Parameter an EINER Stelle: ID, Name, Bereich, Standard, Einheit, Tooltip.
// IDs bleiben für immer gleich (Automation, gespeicherte Projekte). Neue Parameter bekommen die Versionsnummer,
// in der sie dazukommen (juce::ParameterID). Fehlen Parameter in einem alten Zustand, bekommen sie ihren Standardwert.
//
// Der Index P::... ist nur intern (schneller Zugriff im Audio-Thread) und darf sich ändern - gespeichert wird die ID.
namespace ayx::params
{
    constexpr int stateVersion = 9;     // 1 = Vorabformat, 2 = Schritt 1, 3 = komplett mit IDEA, 4 = v2 (KEYS/VOX/GRAIN, BLEND, ATMOS, ohne IDEA), 5 = TINE, Pitch-Hüllkurve, WARP, 6 = ARP, PUMP, 7 = LOW CUT, CLICK, 8 = IDEA-Generator (IDEAGEN), 9 = BODY

    // Die Regler eines Layers - für A und B in derselben Reihenfolge (Abstand LayerStride)
#define AYX_LAYER_PARAMS(L) \
    L##Engine, L##On, L##Level, L##Octave, L##Detune, L##Pan, \
    L##BellBright, L##BellDecay, L##BellInharm, \
    L##PluckDamp, L##PluckPick, L##PluckDecay, \
    L##PadMorph, L##PadUnison, \
    L##AirVowel, L##AirBreath, L##AirVibrato, \
    L##KeysTone, L##KeysDecay, L##KeysWarm, \
    L##VoxVowel, L##VoxFormant, L##VoxMove, \
    L##GrainDensity, L##GrainSize, L##GrainSpread, \
    L##TineTone, L##TineBark, L##TineDecay, \
    L##BodyKind, L##BodyTone, L##BodyLife, \
    L##Cutoff, L##Reso, L##FenvAmt, L##Keytrack, \
    L##Attack, L##Decay, L##Sustain, L##Release, \
    L##FAttack, L##FDecay, L##FSustain, L##FRelease, \
    L##PitchEnv, L##PitchTime, \
    L##LowCut, L##Click

    enum P : int
    {
        // Makros und global
        Mood, Space, Grit, Motion, Out, Tune, Blend,
        PolyMode, Legato, Glide, BendRange, VelSens,
        // Layer A und B
        AYX_LAYER_PARAMS (A),
        AYX_LAYER_PARAMS (B),
        // Effekte: Tape -> Wobble -> Chorus -> Delay -> Hall (+ Shimmer, Reverse)
        TapeOn, TapeDrive, TapeCrush, TapeNoise, TapeTone,
        WobOn, WobDepth, WobRate,
        ChoOn, ChoMix, ChoRate, ChoDepth,
        DlyOn, DlyMix, DlySync, DlyDiv, DlyTime, DlyFeedback, DlyTone,
        RevOn, RevMix, RevSize, RevDecay, RevPredelay, RevDamp, ShimMix, RvsMix, RvsLen,
        Width,
        // WARP: ein Effekt-Platz mit wählbarem Effekt (Phaser, Auto-Pan, Ring, Kamm, Frequenz-Shift, Stutter)
        WarpType, WarpAmount, WarpRate, WarpSync, WarpDiv, WarpMix,
        // langsame Bewegung (MOTION)
        DriftRate, DriftPitch, DriftCutoff, DriftPan,
        // LFO 1 -> Filter, LFO 2 -> Lautstärke (feste Ziele)
        L1Shape, L1Rate, L1Sync, L1Div, L1Depth,
        L2Shape, L2Rate, L2Sync, L2Div, L2Depth,
        // Spielhilfen
        ScaleOn, ScaleRoot, ScaleType, ChordType, Strum, Humanize,
        // Geräusch-Ebene und Tempo (Standalone)
        AtmosType, AtmosLevel,
        // ARP (Arpeggiator) und PUMP (Sidechain-Pumpen im Takt) - gehören zum Sound eines Presets
        ArpOn, ArpMode, ArpDiv, ArpOct, ArpGate, PumpAmount, PumpDiv,
        VibDepth, VibRate,
        Bpm,
        Count
    };
#undef AYX_LAYER_PARAMS

    constexpr int LayerStride = BEngine - AEngine;
    // Parameter eines Layers: lp (1, ACutoff) == BCutoff
    constexpr int lp (int layer, int aParam) noexcept { return aParam + layer * LayerStride; }

    enum class Kind { Float, Int, Choice, Bool };

    struct Def
    {
        P index;
        juce::String id;
        juce::String name;      // Name im Host
        juce::String label;     // kurze Beschriftung am Regler
        Kind kind;
        float min, max, def;
        float centre;           // > 0: logarithmisch wirkende Skala mit diesem Wert in der Mitte
        juce::String unit;      // "%", "dB", "Hz", "ms", "s", "ct", "st", ""
        juce::String tip;
        int version;
    };

    const std::vector<Def>& defs();
    const Def& def (int index);
    int indexOf (const juce::String& id);          // -1 = unbekannt

    // Auswahl-Listen
    juce::StringArray choicesFor (int index);
    // Gehört der Parameter zum Klang (Preset) oder zum Song (Spielhilfen, Tempo)?
    constexpr bool isSoundParam (int i) noexcept { return ! ((i >= ScaleOn && i <= Humanize) || i == Bpm); }

    juce::StringArray engineNames();               // BELL, PLUCK, PAD, AIR, KEYS, VOX, GRAIN, TINE, BODY
    juce::StringArray atmosNames();
    juce::StringArray warpNames();
    juce::StringArray arpModeNames();              // UP, DOWN, UP/DOWN, RANDOM, PLAYED                 // OFF, PHASER, AUTOPAN, RING, COMB, SHIFT, STUTTER                // OFF, VINYL, RAIN, WIND, TAPE, STATIC
    juce::StringArray scaleNames();
    juce::StringArray chordNames();
    juce::StringArray noteNames();                 // C, C#, ...
    juce::StringArray divNames();                  // Notenwerte für Sync
    float divBeats (int divIndex);                 // Länge in Vierteln

    juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    // Wertebereich (auch für den Audio-Thread: normiert <-> echt)
    juce::NormalisableRange<float> rangeOf (const Def&);
    bool isContinuous (const Def&);

    // Wert als Text (wie am Regler angezeigt)
    juce::String toText (const Def&, float value);
}
