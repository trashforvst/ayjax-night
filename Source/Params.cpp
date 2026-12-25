#include "Params.h"

#include <unordered_map>

namespace ayx::params
{
    namespace
    {
        using K = Kind;

        struct LayerTemplate
        {
            const char* suffix; const char* name; const char* label; K kind;
            float min, max, defA, defB, centre; const char* unit; const char* tip;
        };

        // Die Regler eines Layers (Reihenfolge = AYX_LAYER_PARAMS in Params.h)
        const LayerTemplate layerTemplates[] = {
            { "engine", "Engine", "ENGINE", K::Choice, 0.f, 8.f, 0.f, 2.f, 0.f, "", "Instrument of this sound: BELL, PLUCK, PAD, AIR, KEYS, FORMANT, GRAIN, TINE or BODY." },
            { "on", "On", "ON", K::Bool, 0.f, 1.f, 1.f, 0.f, 0.f, "", "Switch this layer on or off." },
            { "level", "Level", "LEVEL", K::Float, -36.f, 6.f, 0.f, -6.f, 0.f, "dB", "Level of this layer." },
            { "octave", "Octave", "OCT", K::Int, -3.f, 3.f, 0.f, 0.f, 0.f, "", "Octave of this layer." },
            { "detune", "Detune", "DETUNE", K::Float, -50.f, 50.f, 0.f, 0.f, 0.f, "ct", "Fine tuning of this layer in cents." },
            { "pan", "Pan", "PAN", K::Float, -100.f, 100.f, 0.f, 0.f, 0.f, "", "Stereo position of this layer." },
            { "bellBright", "Bell Brightness", "BRIGHT", K::Float, 0.f, 100.f, 50.f, 50.f, 0.f, "%", "BELL: how glassy and rich the strike is (FM amount)." },
            { "bellDecay", "Bell Decay", "DECAY", K::Float, 0.1f, 20.f, 3.f, 3.f, 2.f, "s", "BELL: how long the bell rings." },
            { "bellInharm", "Bell Inharmonic", "INHARM", K::Float, 0.f, 100.f, 40.f, 40.f, 0.f, "%", "BELL: from soft and tonal to metallic and bell-like." },
            { "pluckDamp", "Pluck Damping", "DAMP", K::Float, 0.f, 100.f, 40.f, 40.f, 0.f, "%", "PLUCK: how fast the highs die away (bright to soft string)." },
            { "pluckPick", "Pluck Position", "PICK", K::Float, 0.f, 100.f, 30.f, 30.f, 0.f, "%", "PLUCK: where the string is plucked (bridge = thin, middle = round)." },
            { "pluckDecay", "Pluck Decay", "DECAY", K::Float, 0.1f, 20.f, 2.5f, 2.5f, 2.f, "s", "PLUCK: how long the string rings." },
            { "padMorph", "Pad Shape", "SHAPE", K::Float, 0.f, 100.f, 35.f, 35.f, 0.f, "%", "PAD: wave shape from soft sine over buzzy saw to hollow pulse." },
            { "padUnison", "Pad Voices", "VOICES", K::Float, 0.f, 100.f, 45.f, 45.f, 0.f, "%", "PAD: 1 to 7 slightly detuned voices, spread wider across the stereo field." },
            { "airVowel", "Air Vowel", "VOWEL", K::Float, 0.f, 100.f, 30.f, 30.f, 0.f, "%", "AIR: vowel from Aah over Ooh to Uuh." },
            { "airBreath", "Air Breath", "BREATH", K::Float, 0.f, 100.f, 30.f, 30.f, 0.f, "%", "AIR: how much breath noise is in the voice." },
            { "airVibrato", "Air Vibrato", "VIBRATO", K::Float, 0.f, 100.f, 25.f, 25.f, 0.f, "%", "AIR: slow, slightly uneven vibrato." },
            { "keysTone", "Keys Tone", "TONE", K::Float, 0.f, 100.f, 45.f, 45.f, 0.f, "%", "KEYS: soft felt hammer (dark) to hard hammer (bright)." },
            { "keysDecay", "Keys Decay", "DECAY", K::Float, 1.f, 40.f, 12.f, 12.f, 8.f, "s", "KEYS: how long the strings ring when you hold the key." },
            { "keysWarm", "Keys Warmth", "WARM", K::Float, 0.f, 100.f, 25.f, 25.f, 0.f, "%", "KEYS: perfectly tuned and crystal clean to warm, slightly detuned strings." },
            { "voxVowel", "Formant Vowel", "VOWEL", K::Float, 0.f, 100.f, 0.f, 0.f, 0.f, "%", "FORMANT: vowel colour of the tone - AH, EH, EE, OH, OO." },
            { "voxFormant", "Formant Size", "SIZE", K::Float, 0.f, 100.f, 50.f, 50.f, 0.f, "%", "FORMANT: big, dark throat to small, bright throat." },
            { "voxMove", "Formant Glide", "GLIDE", K::Float, 0.f, 100.f, 35.f, 35.f, 0.f, "%", "FORMANT: 0 = steady vowel, more = every note starts with a vowel glide and a breath." },
            { "grainDensity", "Grain Density", "DENSITY", K::Float, 0.f, 100.f, 50.f, 50.f, 0.f, "%", "GRAIN: a few single sparkles to a dense cloud." },
            { "grainSize", "Grain Size", "SIZE", K::Float, 0.f, 100.f, 55.f, 55.f, 0.f, "%", "GRAIN: short glitchy grains to long, soft grains." },
            { "grainSpread", "Grain Spread", "SPREAD", K::Float, 0.f, 100.f, 35.f, 35.f, 0.f, "%", "GRAIN: all on the note, then octaves, fifths and shimmering in-between tones." },
            { "tineTone", "Tine Tone", "TONE", K::Float, 0.f, 100.f, 45.f, 45.f, 0.f, "%", "TINE: soft, round hammer to a hard hammer with a glassy bell ping on top." },
            { "tineBark", "Tine Bark", "BARK", K::Float, 0.f, 100.f, 35.f, 35.f, 0.f, "%", "TINE: clean and mellow to a growling bark when you play hard." },
            { "tineDecay", "Tine Decay", "DECAY", K::Float, 0.5f, 30.f, 6.f, 6.f, 5.f, "s", "TINE: how long the tines ring when you hold the key." },
            { "bodyKind", "Body Type", "BODY", K::Choice, 0.f, 3.f, 0.f, 0.f, 0.f, "", "BODY: nylon guitar, bowed cello, dark reed or soft horn." },
            { "bodyTone", "Body Tone", "TONE", K::Float, 0.f, 100.f, 40.f, 40.f, 0.f, "%", "BODY: soft and dark to bright - fingertip to nail, light to firm bow, soft to full breath." },
            { "bodyLife", "Body Life", "LIFE", K::Float, 0.f, 100.f, 50.f, 50.f, 0.f, "%", "BODY: how alive it plays - vibrato, slides and tiny changes. NYLON: how long the string rings." },
            { "cutoff", "Cutoff", "CUTOFF", K::Float, 20.f, 20000.f, 9000.f, 6000.f, 1000.f, "Hz", "Low-pass filter of this layer." },
            { "reso", "Resonance", "RESO", K::Float, 0.f, 100.f, 10.f, 10.f, 0.f, "%", "Filter resonance." },
            { "fenvAmt", "Filter Env", "ENV", K::Float, -100.f, 100.f, 20.f, 10.f, 0.f, "%", "How far the filter envelope opens the filter." },
            { "keytrack", "Key Track", "KEY", K::Float, 0.f, 100.f, 50.f, 50.f, 0.f, "%", "Higher notes open the filter more." },
            { "attack", "Attack", "ATTACK", K::Float, 0.f, 10000.f, 1.f, 600.f, 300.f, "ms", "Amp envelope: fade-in time." },
            { "decay", "Decay", "DECAY", K::Float, 1.f, 20000.f, 1500.f, 2000.f, 1000.f, "ms", "Amp envelope: time to fall to the sustain level." },
            { "sustain", "Sustain", "SUSTAIN", K::Float, 0.f, 100.f, 100.f, 100.f, 0.f, "%", "Amp envelope: level while the key is held." },
            { "release", "Release", "RELEASE", K::Float, 1.f, 20000.f, 1500.f, 2500.f, 1000.f, "ms", "Amp envelope: fade-out after the key is released." },
            { "fattack", "Filter Attack", "ATTACK", K::Float, 0.f, 10000.f, 1.f, 800.f, 300.f, "ms", "Filter envelope: rise time." },
            { "fdecay", "Filter Decay", "DECAY", K::Float, 1.f, 20000.f, 700.f, 3000.f, 1000.f, "ms", "Filter envelope: fall time." },
            { "fsustain", "Filter Sustain", "SUSTAIN", K::Float, 0.f, 100.f, 0.f, 40.f, 0.f, "%", "Filter envelope: level while the key is held." },
            { "frelease", "Filter Release", "RELEASE", K::Float, 1.f, 20000.f, 900.f, 2500.f, 1000.f, "ms", "Filter envelope: fall after release." },
            { "pitchEnv", "Pitch Env", "PITCH", K::Float, -24.f, 24.f, 0.f, 0.f, 0.f, "st", "Every note starts this many semitones away and slides into tune (minus = from below)." },
            { "pitchTime", "Pitch Time", "TIME", K::Float, 1.f, 3000.f, 120.f, 120.f, 200.f, "ms", "How long the slide into tune takes." },
            { "lowcut", "Low Cut", "LOW CUT", K::Float, 20.f, 2000.f, 20.f, 20.f, 200.f, "Hz", "High-pass of this layer (12 dB/oct): takes away low end so stacked layers stay clean instead of muddy. 20 Hz = off." },
            { "click", "Click", "CLICK", K::Float, 0.f, 100.f, 0.f, 0.f, 0.f, "%", "A short tick at the start of every note (louder when you play harder): gives soft sounds a defined, expensive attack." },
        };
        static_assert (sizeof (layerTemplates) / sizeof (layerTemplates[0]) == static_cast<size_t> (LayerStride), "Layer-Vorlage passt nicht zu AYX_LAYER_PARAMS");

        std::vector<Def> build()
        {
            std::vector<Def> t;
            auto add = [&t] (P i, const char* id, const char* name, const char* label, K kind, float mn, float mx, float df, float centre,
                             const char* unit, const char* tip, int version = 1)
            {
                t.push_back ({ i, id, name, label, kind, mn, mx, df, centre, unit, tip, version });
            };

            add (Mood,   "mood",   "Mood",   "MOOD",   K::Float, 0.f, 100.f, 50.f, 0.f, "%",  "MOOD: dark to bright. Moves filter, FM brightness, overtones and tape tone at once.");
            add (Space,  "space",  "Space",  "SPACE",  K::Float, 0.f, 100.f, 50.f, 0.f, "%",  "SPACE: dry to huge. Moves hall, delay, pre-delay and stereo width.");
            add (Grit,   "grit",   "Grit",   "GRIT",   K::Float, 0.f, 100.f, 50.f, 0.f, "%",  "GRIT: clean to broken. Moves tape drive, bit reduction, hiss and VHS wobble.");
            add (Motion, "motion", "Motion", "MOTION", K::Float, 0.f, 100.f, 50.f, 0.f, "%",  "MOTION: still to alive. Slow drift of pitch, filter and pan, plus chorus.");
            add (Out,    "out",    "Output", "OUT",    K::Float, -24.f, 12.f, 0.f, 0.f, "dB", "Output level. A soft limiter keeps the output from clipping.");
            add (Tune,   "tune",   "Tune",   "TUNE",   K::Float, -100.f, 100.f, 0.f, 0.f, "ct", "Master tuning in cents (100 cents = 1 semitone).");
            add (Blend,  "blend",  "Blend",  "BLEND",  K::Float, 0.f, 100.f, 50.f, 0.f, "%",  "BLEND: only sound A (left), both (middle), only sound B (right).", 4);
            add (PolyMode,  "polyMode",  "Voice Mode", "MODE",   K::Choice, 0.f, 1.f, 0.f, 0.f, "", "POLY plays up to 16 notes. MONO plays one note at a time (with glide).");
            add (Legato,    "legato",    "Legato",     "LEGATO", K::Bool,   0.f, 1.f, 1.f, 0.f, "", "Mono: overlapping notes glide without a new attack.");
            add (Glide,     "glide",     "Glide",      "GLIDE",  K::Float,  0.f, 2000.f, 0.f, 200.f, "ms", "Mono: time to slide from one note to the next.");
            add (BendRange, "bendRange", "Bend Range", "BEND",   K::Int,    0.f, 24.f, 2.f, 0.f, "st", "Pitch bend range in semitones.");
            add (VelSens,   "velSens",   "Velocity",   "VEL",    K::Float,  0.f, 100.f, 70.f, 0.f, "%",  "How much velocity changes level and brightness.");

            for (int layer = 0; layer < 2; ++layer)
            {
                const juce::String pre = layer == 0 ? "a_" : "b_", namePre = layer == 0 ? "A " : "B ";
                for (int k = 0; k < LayerStride; ++k)
                {
                    const auto& lt = layerTemplates[k];
                    // Layer A: Parameter aus Schritt 1 behalten Version 1; neue (a_on, PAD, AIR) und ganz Layer B: Version 2
                    const juce::String suf (lt.suffix);
                    const bool old = layer == 0 && ! (suf == "on" || suf.startsWith ("pad") || suf.startsWith ("air"));
                    const bool v4 = suf.startsWith ("keys") || suf.startsWith ("vox") || suf.startsWith ("grain");
                    const bool v5 = suf.startsWith ("tine") || suf.startsWith ("pitch");
                    const bool v9 = suf.startsWith ("body");
                    const bool v7 = suf == "lowcut" || suf == "click";
                    t.push_back ({ static_cast<P> (lp (layer, AEngine + k)), pre + suf, namePre + lt.name, lt.label, lt.kind, lt.min, lt.max,
                                   layer == 0 ? lt.defA : lt.defB, lt.centre, lt.unit, lt.tip, v9 ? 9 : v7 ? 7 : (v5 ? 5 : (v4 ? 4 : (old ? 1 : 2))) });
                }
            }

            add (TapeOn,    "tape_on",    "Tape On",    "TAPE",  K::Bool,  0.f, 1.f, 1.f, 0.f, "", "Tape stage on/off.");
            add (TapeDrive, "tape_drive", "Tape Drive", "DRIVE", K::Float, 0.f, 100.f, 15.f, 0.f, "%", "Tape saturation (oversampled).");
            add (TapeCrush, "tape_crush", "Tape Crush", "CRUSH", K::Float, 0.f, 100.f, 0.f, 0.f, "%", "Bit reduction for a broken, lo-fi edge.");
            add (TapeNoise, "tape_noise", "Tape Hiss",  "HISS",  K::Float, 0.f, 100.f, 10.f, 0.f, "%", "Tape hiss. It follows the sound and is silent when nothing plays.");
            add (TapeTone,  "tape_tone",  "Tape Tone",  "TONE",  K::Float, 0.f, 100.f, 25.f, 0.f, "%", "Tape high-end loss (more = darker, older).");

            add (WobOn,    "wob_on",    "Wobble On",    "WOBBLE", K::Bool,  0.f, 1.f, 1.f, 0.f, "", "VHS wobble on/off.", 2);
            add (WobDepth, "wob_depth", "Wobble Depth", "DEPTH",  K::Float, 0.f, 100.f, 0.f, 0.f, "%", "How far the pitch wavers (wow and flutter of an old tape).", 2);
            add (WobRate,  "wob_rate",  "Wobble Speed", "SPEED",  K::Float, 0.f, 100.f, 40.f, 0.f, "%", "Slow, uneven wow to faster flutter.", 2);

            add (ChoOn,    "cho_on",    "Chorus On",    "CHORUS", K::Bool,  0.f, 1.f, 1.f, 0.f, "", "Chorus / ensemble on/off.", 2);
            add (ChoMix,   "cho_mix",   "Chorus Mix",   "MIX",    K::Float, 0.f, 100.f, 0.f, 0.f, "%", "Chorus amount.", 2);
            add (ChoRate,  "cho_rate",  "Chorus Rate",  "RATE",   K::Float, 0.05f, 5.f, 0.35f, 0.5f, "Hz", "Chorus speed.", 2);
            add (ChoDepth, "cho_depth", "Chorus Depth", "DEPTH",  K::Float, 0.f, 100.f, 50.f, 0.f, "%", "Chorus depth.", 2);

            add (DlyOn,       "dly_on",       "Delay On",       "DELAY",  K::Bool,   0.f, 1.f, 1.f, 0.f, "", "Ping-pong delay on/off.", 2);
            add (DlyMix,      "dly_mix",      "Delay Mix",      "MIX",    K::Float,  0.f, 100.f, 0.f, 0.f, "%", "Delay amount.", 2);
            add (DlySync,     "dly_sync",     "Delay Sync",     "SYNC",   K::Bool,   0.f, 1.f, 1.f, 0.f, "", "Lock the delay time to the song tempo.", 2);
            add (DlyDiv,      "dly_div",      "Delay Note",     "NOTE",   K::Choice, 0.f, 10.f, 3.f, 0.f, "", "Delay time as a note value (when SYNC is on).", 2);
            add (DlyTime,     "dly_time",     "Delay Time",     "TIME",   K::Float,  10.f, 2000.f, 375.f, 300.f, "ms", "Delay time in milliseconds (when SYNC is off).", 2);
            add (DlyFeedback, "dly_feedback", "Delay Feedback", "FDBK",   K::Float,  0.f, 95.f, 35.f, 0.f, "%", "How many repeats.", 2);
            add (DlyTone,     "dly_tone",     "Delay Tone",     "TONE",   K::Float,  0.f, 100.f, 40.f, 0.f, "%", "Repeats get darker with more TONE.", 2);

            add (RevOn,       "rev_on",       "Hall On",        "HALL",  K::Bool,  0.f, 1.f, 1.f, 0.f, "", "Hall on/off.");
            add (RevMix,      "rev_mix",      "Hall Mix",       "MIX",   K::Float, 0.f, 100.f, 30.f, 0.f, "%", "Hall amount.");
            add (RevSize,     "rev_size",     "Hall Size",      "SIZE",  K::Float, 0.f, 100.f, 55.f, 0.f, "%", "From small room to cathedral.");
            add (RevDecay,    "rev_decay",    "Hall Decay",     "DECAY", K::Float, 0.3f, 20.f, 3.5f, 3.f, "s", "Hall decay time.");
            add (RevPredelay, "rev_predelay", "Hall Pre-Delay", "PRE",   K::Float, 0.f, 250.f, 20.f, 0.f, "ms", "Gap before the hall starts.");
            add (RevDamp,     "rev_damp",     "Hall Damping",   "DAMP",  K::Float, 1000.f, 18000.f, 5000.f, 5000.f, "Hz", "Highs in the hall tail (lower = darker).");
            add (ShimMix,     "shim_mix",     "Shimmer",        "SHIMMER", K::Float, 0.f, 100.f, 0.f, 0.f, "%", "Octave-up shimmer inside the hall.", 2);
            add (RvsMix,      "rvs_mix",      "Reverse",        "REVERSE", K::Float, 0.f, 100.f, 0.f, 0.f, "%", "Reversed hall that swells into the notes - great for transitions.", 2);
            add (RvsLen,      "rvs_len",      "Reverse Length", "LENGTH",  K::Float, 100.f, 2000.f, 600.f, 600.f, "ms", "Length of the reversed swell.", 2);
            add (Width,       "width",        "Stereo Width",   "WIDTH", K::Float, 0.f, 200.f, 100.f, 0.f, "%", "Stereo width of the whole sound.");

            add (WarpType,   "warp_type",   "Warp",        "WARP",   K::Choice, 0.f, 6.f, 0.f, 0.f, "", "Special effect: phaser, auto-pan, ring modulator, comb resonator, frequency shifter or stutter.", 5);
            add (WarpAmount, "warp_amount", "Warp Amount", "AMOUNT", K::Float,  0.f, 100.f, 50.f, 0.f, "%", "Main control of the warp effect (depth, pitch of ring/comb, shift, stutter chance).", 5);
            add (WarpRate,   "warp_rate",   "Warp Rate",   "RATE",   K::Float,  0.02f, 20.f, 0.5f, 1.f, "Hz", "Speed of the warp effect (when SYNC is off).", 5);
            add (WarpSync,   "warp_sync",   "Warp Sync",   "SYNC",   K::Bool,   0.f, 1.f, 1.f, 0.f, "", "Lock the warp effect to the song tempo.", 5);
            add (WarpDiv,    "warp_div",    "Warp Note",   "NOTE",   K::Choice, 0.f, 10.f, 4.f, 0.f, "", "Warp speed as a note value (when SYNC is on). STUTTER repeats slices of this length.", 5);
            add (WarpMix,    "warp_mix",    "Warp Mix",    "MIX",    K::Float,  0.f, 100.f, 50.f, 0.f, "%", "How much of the warp effect you hear.", 5);

            add (DriftRate,   "drift_rate",   "Drift Rate",   "RATE",   K::Float, 0.02f, 4.f, 0.3f, 0.4f, "Hz", "Speed of the slow movement.");
            add (DriftPitch,  "drift_pitch",  "Drift Pitch",  "PITCH",  K::Float, 0.f, 40.f, 3.f, 0.f, "ct", "How far the pitch drifts (per voice).");
            add (DriftCutoff, "drift_cutoff", "Drift Filter", "FILTER", K::Float, 0.f, 100.f, 10.f, 0.f, "%", "How far the filter drifts.");
            add (DriftPan,    "drift_pan",    "Drift Pan",    "PAN",    K::Float, 0.f, 100.f, 10.f, 0.f, "%", "How far the voices wander in the stereo field.");

            add (L1Shape, "lfo1_shape", "LFO 1 Shape", "SHAPE", K::Choice, 0.f, 4.f, 0.f, 0.f, "", "LFO 1 wave shape. LFO 1 moves the filter of both layers.", 2);
            add (L1Rate,  "lfo1_rate",  "LFO 1 Rate",  "RATE",  K::Float, 0.02f, 20.f, 0.5f, 1.f, "Hz", "LFO 1 speed (when SYNC is off).", 2);
            add (L1Sync,  "lfo1_sync",  "LFO 1 Sync",  "SYNC",  K::Bool,  0.f, 1.f, 0.f, 0.f, "", "Lock LFO 1 to the song tempo.", 2);
            add (L1Div,   "lfo1_div",   "LFO 1 Note",  "NOTE",  K::Choice, 0.f, 10.f, 2.f, 0.f, "", "LFO 1 speed as a note value (when SYNC is on).", 2);
            add (L1Depth, "lfo1_depth", "LFO 1 Filter", "FILTER", K::Float, 0.f, 100.f, 0.f, 0.f, "%", "How far LFO 1 moves the filter (up to +/- 3 octaves).", 2);
            add (L2Shape, "lfo2_shape", "LFO 2 Shape", "SHAPE", K::Choice, 0.f, 4.f, 0.f, 0.f, "", "LFO 2 wave shape. LFO 2 moves the volume (tremolo / gate).", 2);
            add (L2Rate,  "lfo2_rate",  "LFO 2 Rate",  "RATE",  K::Float, 0.02f, 20.f, 4.f, 1.f, "Hz", "LFO 2 speed (when SYNC is off).", 2);
            add (L2Sync,  "lfo2_sync",  "LFO 2 Sync",  "SYNC",  K::Bool,  0.f, 1.f, 1.f, 0.f, "", "Lock LFO 2 to the song tempo.", 2);
            add (L2Div,   "lfo2_div",   "LFO 2 Note",  "NOTE",  K::Choice, 0.f, 10.f, 4.f, 0.f, "", "LFO 2 speed as a note value (when SYNC is on).", 2);
            add (L2Depth, "lfo2_depth", "LFO 2 Volume", "VOLUME", K::Float, 0.f, 100.f, 0.f, 0.f, "%", "How deep LFO 2 moves the volume.", 2);

            add (ScaleOn,   "scale_on",   "Scale Lock",  "SCALE", K::Bool,   0.f, 1.f, 0.f, 0.f, "", "Pull every played note onto the chosen key and scale.", 2);
            add (ScaleRoot, "scale_root", "Key",         "KEY",   K::Choice, 0.f, 11.f, 0.f, 0.f, "", "Key (root note) for SCALE LOCK and chords.", 2);
            add (ScaleType, "scale_type", "Scale",       "SCALE", K::Choice, 0.f, 9.f, 0.f, 0.f, "", "Scale for SCALE LOCK and chords.", 2);
            add (ChordType, "chord_type", "Chord",       "CHORD", K::Choice, 0.f, 12.f, 0.f, 0.f, "", "One key plays a whole chord. SCALE chords follow the chosen key.", 2);
            add (Strum,     "strum",      "Strum",       "STRUM", K::Float,  0.f, 200.f, 0.f, 0.f, "ms", "Chord notes start one after another, like a strummed guitar.", 2);
            add (Humanize,  "humanize",   "Humanize",    "HUMAN", K::Float,  0.f, 100.f, 0.f, 0.f, "%", "Small random changes of timing, velocity and tuning.", 2);

            add (AtmosType,  "atmos_type",  "Atmos",       "ATMOS", K::Choice, 0.f, 5.f, 0.f, 0.f, "", "A noise layer under the sound: vinyl crackle, rain, wind, tape or radio static.", 4);
            add (AtmosLevel, "atmos_level", "Atmos Level", "LEVEL", K::Float,  0.f, 100.f, 40.f, 0.f, "%", "How loud the noise layer is. It fades in with your notes and out after them.", 4);

            add (ArpOn,      "arp_on",      "Arp",         "ARP",    K::Bool,   0.f, 1.f, 0.f, 0.f, "", "Arpeggiator: held notes (and chords) play one after another in time.", 6);
            add (ArpMode,    "arp_mode",    "Arp Mode",    "MODE",   K::Choice, 0.f, 4.f, 0.f, 0.f, "", "Order of the notes: up, down, up and down, random or as played.", 6);
            add (ArpDiv,     "arp_div",     "Arp Rate",    "RATE",   K::Choice, 0.f, 10.f, 4.f, 0.f, "", "Note value of one arp step.", 6);
            add (ArpOct,     "arp_oct",     "Arp Octaves", "OCT",    K::Int,    1.f, 3.f, 1.f, 0.f, "", "How many octaves the arp climbs.", 6);
            add (ArpGate,    "arp_gate",    "Arp Gate",    "GATE",   K::Float,  5.f, 100.f, 60.f, 0.f, "%", "How long each arp note sounds (short = staccato).", 6);
            add (PumpAmount, "pump_amount", "Pump",        "PUMP",   K::Float,  0.f, 100.f, 0.f, 0.f, "%", "Sidechain pumping in time: the sound ducks on every beat and swells back.", 6);
            add (PumpDiv,    "pump_div",    "Pump Rate",   "RATE",   K::Choice, 0.f, 10.f, 2.f, 0.f, "", "How often it pumps (1/4 = every beat).", 6);
            add (VibDepth,   "vib_depth",   "Vibrato",     "VIBRATO", K::Float, 0.f, 100.f, 0.f, 0.f, "ct", "Pitch vibrato on every note; it fades in after the attack, like a singer.", 6);
            add (VibRate,    "vib_rate",    "Vibrato Rate", "RATE",   K::Float, 1.f, 8.f, 5.f, 0.f, "Hz", "Speed of the vibrato.", 6);
            add (Bpm,         "bpm",          "Tempo",        "BPM",     K::Int,    60.f, 200.f, 140.f, 0.f, "", "Tempo when there is no host (standalone). In a DAW the song tempo is used.", 2);
            return t;
        }

        int decimalsFor (const Def& d, float v)
        {
            const auto& u = d.unit;
            if (u == "s")  return v < 1.f ? 2 : 1;
            if (u == "Hz") return v < 10.f ? 2 : 0;
            if (u == "dB") return 1;
            if (u == "ms") return v < 10.f ? 1 : 0;
            return 0;
        }
    }

    juce::NormalisableRange<float> rangeOf (const Def& d)
    {
        if (d.kind == Kind::Int || d.kind == Kind::Choice || d.kind == Kind::Bool)
            return { d.min, d.max, 1.f };
        juce::NormalisableRange<float> r (d.min, d.max);
        if (d.centre > 0.f) r.setSkewForCentre (d.centre);
        return r;
    }

    bool isContinuous (const Def& d) { return d.kind == Kind::Float; }

    const std::vector<Def>& defs()
    {
        static const std::vector<Def> table = []
        {
            auto t = build();
            jassert (static_cast<int> (t.size()) == Count);
            for (int i = 0; i < static_cast<int> (t.size()); ++i) jassert (static_cast<int> (t[static_cast<size_t> (i)].index) == i);
            return t;
        }();
        return table;
    }

    const Def& def (int index) { return defs()[static_cast<size_t> (juce::jlimit (0, Count - 1, index))]; }

    int indexOf (const juce::String& id)
    {
        static const std::unordered_map<juce::String, int> map = []
        {
            std::unordered_map<juce::String, int> m;
            for (const auto& d : defs()) m[d.id] = static_cast<int> (d.index);
            return m;
        }();
        const auto it = map.find (id);
        return it == map.end() ? -1 : it->second;
    }

    juce::StringArray engineNames()  { return { "BELL", "PLUCK", "PAD", "AIR", "KEYS", "FORMANT", "GRAIN", "TINE", "BODY" }; }
    juce::StringArray warpNames()    { return { "OFF", "PHASER", "AUTOPAN", "RING", "COMB", "SHIFT", "STUTTER" }; }
    juce::StringArray atmosNames()   { return { "OFF", "VINYL", "RAIN", "WIND", "TAPE", "STATIC" }; }
    juce::StringArray arpModeNames() { return { "UP", "DOWN", "UP/DOWN", "RANDOM", "PLAYED" }; }
    juce::StringArray scaleNames()   { return { "MINOR", "HARMONIC MINOR", "MELODIC MINOR", "PHRYGIAN", "DORIAN", "MAJOR", "MINOR PENTA", "MAJOR PENTA", "HIJAZ", "BLUES" }; }
    juce::StringArray chordNames()   { return { "OFF", "MINOR", "MINOR 7", "MINOR 9", "ADD9", "SUS2", "SUS4", "POWER", "OCTAVE", "MAJOR", "MAJOR 7", "SCALE TRIAD", "SCALE 7TH" }; }
    juce::StringArray noteNames()    { return { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }; }
    juce::StringArray divNames()     { return { "1/1", "1/2", "1/4", "1/8", "1/16", "1/4.", "1/8.", "1/16.", "1/4T", "1/8T", "1/16T" }; }

    float divBeats (int i)
    {
        static const float beats[] = { 4.f, 2.f, 1.f, 0.5f, 0.25f, 1.5f, 0.75f, 0.375f, 2.f / 3.f, 1.f / 3.f, 1.f / 6.f };
        return beats[juce::jlimit (0, 10, i)];
    }

    juce::StringArray choicesFor (int index)
    {
        if (index == AEngine || index == BEngine) return engineNames();
        if (index == ABodyKind || index == BBodyKind) return { "NYLON", "CELLO", "REED", "HORN" };
        if (index == PolyMode) return { "POLY", "MONO" };
        if (index == DlyDiv || index == L1Div || index == L2Div || index == WarpDiv || index == ArpDiv || index == PumpDiv) return divNames();
        if (index == L1Shape || index == L2Shape) return { "SINE", "TRIANGLE", "SAW", "SQUARE", "RANDOM" };
        if (index == ScaleRoot) return noteNames();
        if (index == ScaleType) return scaleNames();
        if (index == ChordType) return chordNames();
        if (index == AtmosType) return atmosNames();
        if (index == WarpType) return warpNames();
        if (index == ArpMode) return arpModeNames();
        return {};
    }

    juce::String toText (const Def& d, float v)
    {
        switch (d.kind)
        {
            case Kind::Bool:   return v > 0.5f ? "ON" : "OFF";
            case Kind::Choice:
            {
                const auto names = choicesFor (d.index);
                return names[juce::jlimit (0, names.size() - 1, juce::roundToInt (v))];
            }
            case Kind::Int:
            {
                const int i = juce::roundToInt (v);
                if (d.index == AOctave || d.index == BOctave) return (i > 0 ? "+" : "") + juce::String (i);
                return juce::String (i) + (d.unit.isNotEmpty() ? " " + d.unit : juce::String());
            }
            case Kind::Float: break;
        }

        const auto& u = d.unit;
        if (d.index == APan || d.index == BPan)
        {
            const int p = juce::roundToInt (v);
            return p == 0 ? "C" : (p < 0 ? "L" + juce::String (-p) : "R" + juce::String (p));
        }
        if (u == "Hz" && v >= 1000.f) return juce::String (v / 1000.f, v >= 10000.f ? 1 : 2) + " kHz";
        if (u == "ms" && v >= 1000.f) return juce::String (v / 1000.f, 2) + " s";
        const bool signedUnit = (u == "dB" || u == "ct") || (d.min < 0.f && u == "%");
        juce::String s = juce::String (v, decimalsFor (d, v));
        if (signedUnit && v > 0.0005f) s = "+" + s;
        return u.isEmpty() ? s : (u == "%" ? s + " %" : s + " " + u);
    }

    juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
    {
        juce::AudioProcessorValueTreeState::ParameterLayout layout;

        for (const auto& d : defs())
        {
            const juce::ParameterID pid { d.id, d.version };
            const Def* dp = &d;
            switch (d.kind)
            {
                case Kind::Bool:
                    layout.add (std::make_unique<juce::AudioParameterBool> (pid, d.name, d.def > 0.5f));
                    break;
                case Kind::Choice:
                    layout.add (std::make_unique<juce::AudioParameterChoice> (pid, d.name, choicesFor (d.index), juce::roundToInt (d.def)));
                    break;
                case Kind::Int:
                    layout.add (std::make_unique<juce::AudioParameterInt> (pid, d.name, juce::roundToInt (d.min), juce::roundToInt (d.max), juce::roundToInt (d.def),
                                    juce::AudioParameterIntAttributes().withStringFromValueFunction ([dp] (int v, int) { return toText (*dp, static_cast<float> (v)); })));
                    break;
                case Kind::Float:
                {
                    auto attrs = juce::AudioParameterFloatAttributes()
                                     .withStringFromValueFunction ([dp] (float v, int) { return toText (*dp, v); })
                                     .withValueFromStringFunction ([dp] (const juce::String& s)
                                     {
                                         auto t = s.trim().toLowerCase();
                                         float mul = 1.f;
                                         if (t.endsWith ("khz")) mul = 1000.f;
                                         if (dp->unit == "ms" && t.endsWith (" s")) mul = 1000.f;
                                         if (dp->index == APan || dp->index == BPan)
                                         {
                                             if (t.startsWith ("l")) return -t.substring (1).getFloatValue();
                                             if (t.startsWith ("r")) return t.substring (1).getFloatValue();
                                             if (t == "c") return 0.f;
                                         }
                                         return t.getFloatValue() * mul;
                                     })
                                     .withLabel (d.unit);
                    layout.add (std::make_unique<juce::AudioParameterFloat> (pid, d.name, rangeOf (d), d.def, attrs));
                    break;
                }
            }
        }
        return layout;
    }
}
