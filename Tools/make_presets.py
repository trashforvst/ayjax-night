#!/usr/bin/env python3
"""Erzeugt die Werkspresets von AYJAX NIGHT (Schritt 6) als JSON.

Die zwölf Presets aus Schritt 1 (bells_01..06, plucks_01..06) bleiben unverändert.
Alle Klänge werden im Plugin berechnet; die Dateien enthalten nur Reglerwerte.
Die Pegel (a_level / b_level) werden danach mit `NightTests --levels` auf etwa -20 LUFS abgeglichen
(siehe Tools/level_presets.py).

    python3 Tools/make_presets.py
"""
import json, os, re

OUT = os.path.join(os.path.dirname(__file__), "..", "Source", "presets", "factory")

# Häufige Effekt-Grundlagen
def hall(mix=30, size=55, decay=3.5, pre=20, damp=5000):
    return {"rev_mix": mix, "rev_size": size, "rev_decay": decay, "rev_predelay": pre, "rev_damp": damp}

def tape(drive=15, crush=0, noise=10, tone=25):
    return {"tape_drive": drive, "tape_crush": crush, "tape_noise": noise, "tape_tone": tone}

def drift(pitch=3, cutoff=10, pan=10, rate=0.3):
    return {"drift_pitch": pitch, "drift_cutoff": cutoff, "drift_pan": pan, "drift_rate": rate}

def delay(mix=15, div="1/8.", fb=35, tone=45):
    return {"dly_mix": mix, "dly_sync": True, "dly_div": div, "dly_feedback": fb, "dly_tone": tone}

def chorus(mix=25, rate=0.35, depth=50):
    return {"cho_mix": mix, "cho_rate": rate, "cho_depth": depth}

def wobble(depth=15, rate=40):
    return {"wob_depth": depth, "wob_rate": rate}

def layer(L, engine, **kw):
    """Layer-Regler mit Präfix a_ / b_. Layer B wird dabei eingeschaltet."""
    pre = "a_" if L == 0 else "b_"
    d = {pre + "engine": engine}
    if L == 1:
        d["b_on"] = True
    for k, v in kw.items():
        d[pre + k] = v
    return d

def merge(*parts):
    out = {}
    for p in parts:
        out.update(p)
    return out

# ---------------------------------------------------------------------------------------------
# Engine-Grundeinstellungen
def bell(L=0, bright=50, dec=3.0, inh=45, cutoff=9000, attack=1, decay=4000, sustain=0, release=1800, **kw):
    return layer(L, "BELL", bellBright=bright, bellDecay=dec, bellInharm=inh, cutoff=cutoff,
                 attack=attack, decay=decay, sustain=sustain, release=release, **kw)

def pluck(L=0, damp=40, pick=30, dec=2.5, cutoff=9000, release=900, **kw):
    return layer(L, "PLUCK", pluckDamp=damp, pluckPick=pick, pluckDecay=dec, cutoff=cutoff, release=release, **kw)

def pad(L=0, morph=35, uni=45, cutoff=3500, attack=900, decay=3000, sustain=85, release=3000,
        fenv=15, fatt=1200, fdec=4000, fsus=40, frel=3000, **kw):
    return layer(L, "PAD", padMorph=morph, padUnison=uni, cutoff=cutoff, attack=attack, decay=decay,
                 sustain=sustain, release=release, fenvAmt=fenv, fattack=fatt, fdecay=fdec, fsustain=fsus,
                 frelease=frel, **kw)

def air(L=0, vowel=30, breath=30, vib=25, cutoff=5000, attack=500, decay=3000, sustain=90, release=2200,
        fenv=0, **kw):
    return layer(L, "AIR", airVowel=vowel, airBreath=breath, airVibrato=vib, cutoff=cutoff, attack=attack,
                 decay=decay, sustain=sustain, release=release, fenvAmt=fenv, **kw)

def keys(L=0, tone=45, dec=12, warm=25, cutoff=14000, release=1800, **kw):
    return layer(L, "KEYS", keysTone=tone, keysDecay=dec, keysWarm=warm, cutoff=cutoff, attack=1, decay=20000, sustain=100,
                 release=release, fenvAmt=0, keytrack=0, **kw)

def vox(L=0, vowel=0, formant=50, move=35, cutoff=10000, attack=6, decay=900, sustain=70, release=350, **kw):
    return layer(L, "FORMANT", voxVowel=vowel, voxFormant=formant, voxMove=move, cutoff=cutoff, attack=attack, decay=decay,
                 sustain=sustain, release=release, fenvAmt=0, **kw)

def grain(L=0, density=50, size=55, spread=35, cutoff=10000, attack=40, decay=3000, sustain=90, release=1800, **kw):
    return layer(L, "GRAIN", grainDensity=density, grainSize=size, grainSpread=spread, cutoff=cutoff, attack=attack,
                 decay=decay, sustain=sustain, release=release, fenvAmt=0, **kw)

def atmos(kind="VINYL", level=35):
    return {"atmos_type": kind, "atmos_level": level}

def blend(v):
    return {"blend": v}

def shim(mix):
    return {"shim_mix": mix}

def rvs(mix, length=700):
    return {"rvs_mix": mix, "rvs_len": length}

def mono(glide=120, legato=True, bend=2):
    return {"polyMode": "MONO", "legato": legato, "glide": glide, "bendRange": bend}

def lfo1(depth, rate=None, div=None, shape="SINE"):
    d = {"lfo1_shape": shape, "lfo1_depth": depth}
    if div is not None:
        d.update({"lfo1_sync": True, "lfo1_div": div})
    else:
        d.update({"lfo1_sync": False, "lfo1_rate": rate if rate is not None else 0.2})
    return d

def lfo2(depth, div="1/8", shape="SQUARE", rate=None):
    d = {"lfo2_shape": shape, "lfo2_depth": depth}
    if rate is not None:
        d.update({"lfo2_sync": False, "lfo2_rate": rate})
    else:
        d.update({"lfo2_sync": True, "lfo2_div": div})
    return d

# ---------------------------------------------------------------------------------------------
P = []  # (Kategorie, Name, Parameter, Makro-Overrides)

def add(cat, name, params, macros=None):
    P.append((cat, name, params, macros))

# BELLS (neu: 8, zusammen mit Schritt 1: 14)
add("Bells", "Sodium Lights", merge(bell(bright=42, dec=4.5, inh=35, cutoff=6500), hall(36, 62, 5, 35, 4200), tape(20, 0, 14, 35), drift(4, 12, 15), delay(12, "1/4", 30, 55)))
add("Bells", "Black Ice Chime", merge(bell(bright=68, dec=2.2, inh=62, cutoff=11000, octave=1), hall(30, 48, 3, 18, 6500), tape(10, 0, 8, 20), drift(2, 8, 18), delay(14, "1/8.", 38, 40)))
add("Bells", "Hollow Steeple", merge(bell(bright=38, dec=8, inh=72, cutoff=5000, octave=-1, decay=9000, release=4000), hall(42, 85, 9, 50, 3500), tape(18, 0, 10, 40), drift(3, 6, 8, 0.2), {"shim_mix": 12}))
add("Bells", "Silver Static", merge(bell(bright=58, dec=2.8, inh=40, cutoff=9000), hall(28, 45, 2.8, 12, 5500), tape(48, 18, 40, 50), drift(6, 15, 12, 0.5), wobble(25, 55)))
add("Bells", "Moon Clock", merge(bell(bright=30, dec=3.5, inh=20, cutoff=5500, fenvAmt=20), hall(30, 55, 4, 25, 4500), tape(15, 0, 10, 30), drift(2, 10, 10), delay(22, "1/4.", 45, 60)))
add("Bells", "Glass Rain", merge(bell(bright=72, dec=1.4, inh=30, cutoff=13000, octave=1, decay=1600, release=900), hall(34, 60, 3.8, 10, 7000), tape(8, 0, 6, 15), drift(3, 5, 25), delay(20, "1/16", 40, 35)))
add("Bells", "Signal Lost", merge(bell(bright=45, dec=3, inh=55, cutoff=7000), hall(26, 45, 3, 20, 4000), tape(35, 30, 30, 55), drift(9, 20, 15, 0.6), wobble(40, 30), lfo2(25, "1/16", "SQUARE")))
add("Bells", "Distant Buoy", merge(bell(bright=25, dec=7, inh=65, cutoff=3800, octave=-1, decay=8000, release=3500), hall(48, 80, 8, 70, 3000), tape(22, 0, 18, 45), drift(5, 8, 12, 0.15), {"rvs_mix": 18, "rvs_len": 900}))

# PLUCKS (neu: 8)
add("Plucks", "Wet Concrete", merge(pluck(damp=55, pick=40, dec=1.6, cutoff=5500), hall(30, 50, 3.2, 20, 4200), tape(25, 0, 14, 40), drift(3, 10, 12), delay(18, "1/8.", 38, 55)))
add("Plucks", "Neon Drip", merge(pluck(damp=22, pick=15, dec=1.2, cutoff=12000, octave=1, release=600), hall(28, 45, 2.8, 12, 6500), tape(12, 0, 8, 20), drift(2, 6, 20), delay(25, "1/16", 42, 35)))
add("Plucks", "Thin Ice Harp", merge(pluck(damp=18, pick=8, dec=3.5, cutoff=14000, release=1500), hall(40, 70, 5.5, 30, 7000), tape(10, 0, 8, 15), drift(2, 5, 18), {"shim_mix": 14}))
add("Plucks", "Smoke Mandolin", merge(pluck(damp=45, pick=22, dec=2, cutoff=7000), hall(30, 50, 3.5, 20, 4500), tape(30, 0, 18, 45), drift(5, 10, 10), chorus(30, 0.6, 40), lfo2(18, "1/32" if False else "1/16", "TRIANGLE")))
add("Plucks", "Basement Lute", merge(pluck(damp=62, pick=45, dec=2.2, cutoff=4200, octave=-1), hall(22, 35, 2, 8, 3500), tape(40, 8, 22, 60), drift(4, 8, 8)))
add("Plucks", "Night Bus Pluck", merge(pluck(damp=35, pick=28, dec=1.8, cutoff=8000), hall(26, 45, 3, 15, 5000), tape(20, 0, 12, 30), drift(3, 10, 12), delay(28, "1/4.", 48, 60)))
add("Plucks", "Faded Photo", merge(pluck(damp=50, pick=35, dec=2.8, cutoff=6000), hall(34, 58, 4.2, 25, 4000), tape(45, 15, 35, 60), drift(8, 15, 12, 0.4), wobble(30, 35)))
add("Plucks", "Rust Kalimba", merge(pluck(damp=60, pick=10, dec=1.4, cutoff=6500, octave=1, release=700), hall(30, 45, 3, 15, 4800), tape(32, 10, 20, 45), drift(4, 8, 14), delay(16, "1/8", 35, 50)))

# PADS (14)
add("Pads", "Underpass", merge(pad(morph=40, uni=55, cutoff=2400), hall(40, 70, 6, 30, 3500), tape(25, 0, 12, 40), drift(5, 20, 20, 0.2), chorus(20, 0.25, 50)))
add("Pads", "Sleeping City", merge(pad(morph=25, uni=50, cutoff=3000, attack=1500, release=4000), hall(45, 75, 7, 40, 4000), tape(15, 0, 10, 30), drift(4, 15, 25, 0.15), lfo1(18, rate=0.08)))
add("Pads", "Grey Cathedral", merge(pad(morph=55, uni=65, cutoff=3200, attack=2000, release=5000, octave=-1), hall(55, 95, 12, 60, 3200), tape(10, 0, 8, 35), drift(3, 10, 15, 0.1), {"shim_mix": 18}))
add("Pads", "Velvet Fog", merge(pad(morph=15, uni=40, cutoff=1800, attack=1200), hall(42, 65, 5.5, 30, 3000), tape(30, 0, 15, 50), drift(4, 25, 20, 0.2), chorus(30, 0.2, 60)))
add("Pads", "Afterglow", merge(pad(morph=45, uni=60, cutoff=4500, fenv=25, attack=700), hall(38, 65, 5, 25, 5500), tape(15, 0, 10, 25), drift(3, 15, 20), delay(14, "1/4", 40, 60)))
add("Pads", "Low Clouds", merge(pad(morph=30, uni=35, cutoff=1500, octave=-1, attack=1000), hall(35, 60, 5, 25, 3000), tape(35, 0, 18, 55), drift(5, 20, 15, 0.12)))
add("Pads", "Cold Breath Pad", merge(pad(morph=70, uni=50, cutoff=2800, attack=1100), hall(40, 70, 6, 35, 4000), tape(20, 0, 14, 35), drift(4, 15, 20), lfo1(25, div="1/1", shape="TRIANGLE")))
add("Pads", "Empty Mall", merge(pad(morph=50, uni=45, cutoff=3500), hall(50, 85, 9, 80, 4500), tape(45, 10, 30, 55), drift(8, 15, 20, 0.25), wobble(30, 25), chorus(25, 0.3, 50)))
add("Pads", "Satellite Drift", merge(pad(morph=85, uni=55, cutoff=3800, attack=800), hall(40, 70, 6, 30, 5000), tape(15, 0, 10, 30), drift(6, 25, 30, 0.35), lfo1(30, rate=0.15, shape="RANDOM")))
add("Pads", "Ashes", merge(pad(morph=35, uni=50, cutoff=2600, attack=1400), hall(42, 70, 6, 35, 3500), tape(55, 35, 40, 65), drift(6, 15, 15, 0.3), wobble(20, 45)))
add("Pads", "Northern Window", merge(pad(morph=20, uni=70, cutoff=5000, fenv=20, attack=900), hall(45, 80, 8, 40, 6000), tape(10, 0, 8, 20), drift(3, 10, 30, 0.2), {"shim_mix": 22}))
add("Pads", "Deep Water", merge(pad(morph=10, uni=30, cutoff=900, octave=-1, attack=1600, reso=25), hall(38, 65, 6, 30, 2500), tape(25, 0, 12, 50), drift(4, 30, 15, 0.1), lfo1(22, div="1/2")))
add("Pads", "Tape Memory", merge(pad(morph=40, uni=45, cutoff=3000, attack=700), hall(32, 55, 4.5, 20, 4000), tape(50, 15, 35, 60), drift(10, 15, 15, 0.45), wobble(45, 30)))
add("Pads", "Haze Machine", merge(pad(morph=60, uni=80, cutoff=4000, attack=1000), hall(45, 75, 7, 40, 4500), tape(20, 0, 12, 35), drift(5, 20, 25, 0.25), chorus(40, 0.4, 60), lfo2(20, "1/8", "TRIANGLE")))

# AIR (13)
add("Air", "Choir Of Ghosts", merge(air(vowel=15, breath=30, vib=30, cutoff=4500), hall(48, 80, 8, 40, 4000), tape(15, 0, 10, 30), drift(4, 10, 25), {"shim_mix": 10}))
add("Air", "Whisper Wall", merge(air(vowel=40, breath=75, vib=15, cutoff=6000, attack=300), hall(40, 65, 5, 30, 5000), tape(15, 0, 12, 30), drift(3, 15, 30)))
add("Air", "Fog Choir", merge(air(vowel=55, breath=40, vib=25, cutoff=3500, attack=800), hall(45, 75, 7, 35, 3500), tape(20, 0, 12, 40), drift(4, 15, 20), chorus(25, 0.3, 50)))
add("Air", "Hollow Voices", merge(air(vowel=85, breath=35, vib=20, cutoff=3000, octave=-1), hall(42, 70, 6, 30, 3500), tape(20, 0, 10, 40), drift(3, 10, 15)))
add("Air", "Breath On Glass", merge(air(vowel=25, breath=60, vib=10, cutoff=7000, attack=200, decay=1200, sustain=30, release=1500), hall(38, 60, 4.5, 20, 6000), tape(10, 0, 8, 20), drift(2, 10, 20), delay(18, "1/8.", 40, 50)))
add("Air", "Lonely Aah", merge(air(vowel=5, breath=25, vib=35, cutoff=5000), hall(40, 70, 6, 35, 4500), tape(15, 0, 10, 30), drift(3, 8, 15), delay(15, "1/4", 35, 60)))
add("Air", "Night Prayer", merge(air(vowel=45, breath=30, vib=20, cutoff=4000, attack=900, release=3500), hall(52, 90, 11, 55, 3500), tape(12, 0, 8, 35), drift(3, 10, 20, 0.15)))
add("Air", "Ooh Static", merge(air(vowel=65, breath=45, vib=25, cutoff=4500), hall(35, 55, 4.5, 20, 4000), tape(45, 25, 40, 55), drift(7, 15, 15, 0.4), wobble(30, 40)))
add("Air", "Frozen Choir", merge(air(vowel=30, breath=35, vib=15, cutoff=6500, attack=700), hall(50, 85, 10, 45, 6500), tape(8, 0, 6, 15), drift(2, 8, 25), {"shim_mix": 25}))
add("Air", "Low Hum Voices", merge(air(vowel=95, breath=20, vib=15, cutoff=2200, octave=-1, attack=600), hall(38, 65, 5.5, 25, 3000), tape(25, 0, 12, 50), drift(4, 12, 15)))
add("Air", "Vapor Hymn", merge(air(vowel=50, breath=40, vib=30, cutoff=4200, attack=1000), hall(48, 80, 8, 40, 4200), tape(20, 0, 12, 35), drift(5, 15, 25, 0.25), chorus(30, 0.25, 55), {"rvs_mix": 15, "rvs_len": 800}))
add("Air", "Distant Singers", merge(air(vowel=20, breath=35, vib=25, cutoff=3200, attack=900), hall(58, 95, 12, 90, 3200), tape(15, 0, 10, 40), drift(4, 10, 30, 0.2)))
add("Air", "Soft Exhale", merge(air(vowel=35, breath=85, vib=5, cutoff=5000, attack=400, decay=2000, sustain=50), hall(40, 65, 5, 25, 4500), tape(10, 0, 6, 25), drift(2, 15, 25)))

# LAYERS (14): zwei Engines zusammen
add("Layers", "Bell Over Fog", merge(bell(0, 45, 3.5, 45, 8000), pad(1, 25, 50, 2200, level=-8), hall(40, 70, 6, 30, 4200), tape(18, 0, 12, 35), drift(4, 12, 18)))
add("Layers", "Harp In The Hall", merge(pluck(0, 25, 15, 3, 11000), air(1, 20, 30, 20, 3500, level=-10), hall(45, 80, 8, 40, 5000), tape(12, 0, 8, 25), drift(3, 8, 20)))
add("Layers", "Glass Choir", merge(bell(0, 60, 2.5, 35, 10000, octave=1), air(1, 30, 35, 25, 4500, level=-6), hall(45, 75, 7, 35, 5500), tape(12, 0, 8, 25), drift(3, 10, 20)))
add("Layers", "Rain On Strings", merge(pluck(0, 40, 25, 2, 8000), pad(1, 35, 55, 2800, level=-10), hall(38, 65, 5, 25, 4500), tape(20, 0, 12, 35), drift(3, 12, 15), delay(15, "1/8.", 38, 50)))
add("Layers", "Crystal Underground", merge(bell(0, 70, 1.8, 55, 12000, octave=1, decay=2200, release=1000), pad(1, 60, 60, 2000, octave=-1, level=-9), hall(40, 70, 6, 30, 4500), tape(25, 5, 15, 40), drift(4, 15, 20)))
add("Layers", "Midnight Service", merge(air(0, 45, 30, 20, 4000, attack=900, release=3500), bell(1, 35, 6, 60, 6000, octave=-1, decay=7000, release=3000, level=-8), hall(55, 90, 11, 50, 3500), tape(12, 0, 8, 35), drift(3, 10, 20, 0.15)))
add("Layers", "Twin Chimes", merge(bell(0, 50, 3, 40, 9000), bell(1, 40, 4, 65, 7000, octave=1, detune=7, level=-7, pan=-30), hall(38, 65, 5, 25, 5000), tape(15, 0, 10, 30), drift(3, 8, 15), {"a_pan": 25}))
add("Layers", "Static Lullaby", merge(pluck(0, 45, 20, 2.5, 7000, octave=1), pad(1, 20, 40, 1800, level=-9), hall(40, 65, 5.5, 30, 4000), tape(45, 20, 35, 55), drift(7, 15, 15, 0.35), wobble(30, 35)))
add("Layers", "Lantern Smoke", merge(pad(0, 30, 45, 2600, attack=200), air(1, 60, 50, 15, 3000, attack=250, level=-8), hall(42, 70, 6.5, 30, 3800), tape(25, 0, 15, 45), drift(5, 20, 20, 0.2), chorus(20, 0.25, 50)))
add("Layers", "Echo Chamber Keys", merge(bell(0, 35, 2.5, 15, 6000, fenvAmt=25), pluck(1, 50, 35, 2, 6000, level=-6), hall(35, 60, 4.5, 20, 4500), tape(20, 0, 12, 35), drift(3, 10, 12), delay(24, "1/4.", 45, 55)))
add("Layers", "Dream Sequence", merge(pluck(0, 30, 18, 2.2, 10000), bell(1, 55, 2.5, 30, 9000, octave=1, level=-9), hall(42, 70, 6, 30, 5500), tape(15, 0, 10, 25), drift(4, 10, 20), delay(22, "1/8", 40, 45), {"shim_mix": 10}))
add("Layers", "City From Above", merge(pad(0, 45, 65, 3500, attack=1200), bell(1, 40, 5, 50, 6000, octave=1, decay=6000, release=3000, level=-12), hall(48, 85, 9, 45, 4500), tape(15, 0, 10, 30), drift(4, 15, 25, 0.2)))
add("Layers", "Shadow Choir Bells", merge(bell(0, 40, 4, 55, 7000, octave=-1, decay=5000, release=2500), air(1, 75, 30, 20, 2800, level=-6), hall(50, 85, 9, 45, 3500), tape(20, 0, 12, 40), drift(3, 10, 18)))
add("Layers", "Moth Wing", merge(pluck(0, 55, 45, 1.6, 6000), air(1, 30, 70, 10, 6000, attack=200, decay=1500, sustain=40, level=-9), hall(36, 60, 4.5, 20, 5000), tape(25, 5, 18, 40), drift(4, 12, 25), delay(16, "1/16", 35, 45)))

# LEADS (13): einstimmig mit Glide
add("Leads", "Night Whistle", merge(air(vowel=70, breath=25, vib=40, cutoff=6000, attack=60, release=600), mono(90), hall(35, 60, 4.5, 30, 5000), tape(15, 0, 8, 25), drift(3, 5, 5), delay(22, "1/8.", 40, 50)))
add("Leads", "Saw In The Dark", merge(pad(morph=52, uni=20, cutoff=2600, attack=8, decay=1200, sustain=80, release=400, fenv=30, fatt=5, fdec=900, fsus=30, frel=600), mono(70), hall(28, 50, 3.5, 20, 4000), tape(35, 0, 15, 40), drift(3, 10, 5), delay(18, "1/8.", 42, 55)))
add("Leads", "Glide Ghost", merge(air(vowel=40, breath=40, vib=30, cutoff=4500, attack=120, release=900), mono(260), hall(42, 70, 6, 35, 4000), tape(15, 0, 10, 30), drift(4, 10, 10), {"shim_mix": 12}))
add("Leads", "Cold Lead", merge(pad(morph=75, uni=15, cutoff=3200, attack=5, decay=900, sustain=75, release=300, fenv=35, fatt=1, fdec=600, fsus=20, frel=400, reso=20), mono(40), hall(25, 45, 3, 15, 5000), tape(25, 5, 12, 35), drift(2, 8, 5), delay(20, "1/16", 35, 45)))
add("Leads", "Hollow Flute", merge(air(vowel=90, breath=45, vib=30, cutoff=5500, attack=80, release=500), mono(60), hall(30, 55, 4, 20, 5000), tape(12, 0, 8, 25), drift(3, 5, 5)))
add("Leads", "Siren Fade", merge(pad(morph=30, uni=25, cutoff=3800, attack=40, release=900, fenv=10), mono(450, True, 12), hall(40, 70, 6, 40, 4000), tape(25, 0, 15, 40), drift(5, 10, 10), lfo1(15, div="1/4")))
add("Leads", "Thin Pulse Lead", merge(pad(morph=92, uni=10, cutoff=4200, attack=4, decay=1500, sustain=70, release=350, fenv=25, fatt=1, fdec=700, fsus=30, frel=500), mono(50), hall(26, 45, 3, 15, 4500), tape(30, 10, 15, 40), drift(2, 8, 5), delay(22, "1/8.", 45, 55)))
add("Leads", "Late Signal", merge(bell(bright=40, dec=4, inh=25, cutoff=6500, decay=4000, sustain=60, release=800), mono(110), hall(32, 55, 4, 25, 4500), tape(35, 20, 30, 50), drift(6, 10, 8, 0.4), wobble(30, 40), delay(18, "1/4", 40, 55)))
add("Leads", "Drill Bell Lead", merge(bell(bright=55, dec=1.8, inh=30, cutoff=9000, decay=1800, sustain=20, release=500), mono(35), hall(24, 40, 2.5, 10, 5500), tape(20, 0, 10, 25), drift(2, 5, 5), delay(20, "1/16", 30, 40)))
add("Leads", "Wire Lead", merge(pluck(damp=28, pick=12, dec=3, cutoff=9000, release=500), mono(80), hall(28, 50, 3.5, 20, 5000), tape(28, 0, 12, 30), drift(3, 8, 5), delay(24, "1/8.", 45, 50)))
add("Leads", "Velvet Whistle", merge(air(vowel=60, breath=15, vib=45, cutoff=4000, attack=80, release=700), mono(160), hall(40, 70, 6, 35, 3800), tape(20, 0, 10, 35), drift(3, 8, 8), chorus(20, 0.3, 40)))
add("Leads", "Dark Portamento", merge(pad(morph=45, uni=30, cutoff=1800, octave=-1, attack=20, decay=2000, sustain=85, release=600, fenv=20, fatt=5, fdec=1200, fsus=40, frel=600), mono(300), hall(30, 55, 4, 20, 3500), tape(40, 0, 18, 50), drift(3, 15, 5)))
add("Leads", "Smoke Signal", merge(pad(morph=58, uni=25, cutoff=3000, attack=30, release=700, fenv=15), air(1, 50, 50, 25, 3500, attack=60, release=700, level=-8), mono(140), hall(36, 60, 5, 30, 4000), tape(30, 5, 18, 45), drift(4, 12, 8), delay(16, "1/8.", 40, 55)))

# ---------------------------------------------------------------------------------------------
# v2: Ambient Trap - Keys, Vox, Textures, Future

# KEYS (14): sauberes Klavier
add("Keys", "Midnight Grand", merge(keys(tone=50, dec=14, warm=15), hall(28, 60, 4, 20, 6000), tape(10, 0, 5, 15), drift(1, 4, 6)))
add("Keys", "Felt Memory", merge(keys(tone=15, dec=10, warm=30, cutoff=5500), hall(35, 62, 4.5, 25, 4200), tape(22, 0, 12, 40), drift(2, 6, 8), atmos("VINYL", 30)))
add("Keys", "Glass Keys", merge(keys(tone=82, dec=9, warm=5), hall(30, 55, 3.5, 15, 7000), delay(18, "1/8.", 38, 40), drift(1, 4, 10)))
add("Keys", "Rainy Window Piano", merge(keys(tone=35, dec=12, warm=20), hall(40, 70, 5.5, 30, 4800), tape(12, 0, 8, 25), drift(2, 6, 10), atmos("RAIN", 45)))
add("Keys", "Old Upright", merge(keys(tone=40, dec=8, warm=70, cutoff=7000), hall(26, 40, 2.5, 10, 4500), tape(40, 8, 25, 55), wobble(25, 35), drift(4, 8, 8), atmos("VINYL", 40)))
add("Keys", "Cloud Keys", merge(keys(tone=40, dec=14, warm=15), grain(1, 30, 60, 40, cutoff=7000, attack=300, level=-6), blend(38), hall(45, 75, 7, 35, 5000), shim(15), drift(2, 6, 15)))
add("Keys", "Late Night Ballad", merge(keys(tone=42, dec=18, warm=20), hall(35, 65, 5, 25, 5200), chorus(15, 0.25, 40), delay(15, "1/4", 35, 55), drift(1, 4, 8)))
add("Keys", "Piano In The Fog", merge(keys(tone=30, dec=14, warm=25, cutoff=8000), air(1, 30, 40, 15, 3500, attack=700, level=-12), blend(40), hall(50, 80, 8, 40, 3800), tape(20, 0, 12, 40), drift(2, 8, 12)))
add("Keys", "Tape Lullaby", merge(keys(tone=30, dec=10, warm=45), hall(32, 55, 4, 20, 4000), tape(45, 10, 30, 60), wobble(35, 30), drift(5, 8, 8, 0.4), atmos("TAPE", 40)))
add("Keys", "Crystal Steps", merge(keys(tone=70, dec=8, warm=10, octave=1), hall(35, 60, 4.5, 20, 6500), delay(25, "1/16", 45, 40), drift(1, 4, 12)))
add("Keys", "Velvet Room Piano", merge(keys(tone=25, dec=12, warm=20, cutoff=9000), hall(20, 30, 1.8, 8, 5500), tape(15, 0, 6, 30), drift(1, 4, 6)))
add("Keys", "Sad Cathedral Keys", merge(keys(tone=45, dec=16, warm=18), hall(55, 95, 10, 50, 3800), shim(10), drift(2, 6, 10)))
add("Keys", "Broken Music Box", merge(keys(tone=85, dec=4, warm=60, octave=2), hall(35, 55, 4, 20, 5000), tape(35, 25, 25, 50), wobble(40, 45), drift(6, 10, 15, 0.5), atmos("VINYL", 50)))
add("Keys", "Snowfall Keys", merge(keys(tone=50, dec=12, warm=12), bell(1, 45, 4, 35, 8000, octave=1, decay=5000, release=2500, level=-14), hall(45, 75, 6.5, 35, 5500), delay(16, "1/8.", 40, 45), drift(2, 6, 12)))

# VOX (14): Vocal Chops und Stimmen
add("Formant", "Ghost Vowel", merge(vox(vowel=0, formant=55, move=40), hall(40, 70, 5.5, 30, 5000), delay(25, "1/8.", 40, 45), drift(2, 6, 10)))
add("Formant", "Angel Chop", merge(vox(vowel=20, formant=75, move=30), hall(45, 80, 7, 40, 6000), delay(20, "1/4", 35, 40), shim(20), drift(2, 6, 12)))
add("Formant", "Oh Glide", merge(vox(vowel=75, formant=50, move=80), hall(35, 60, 4.5, 25, 5000), delay(20, "1/16", 35, 45), drift(2, 6, 10)))
add("Formant", "Whisper Chop", merge(vox(vowel=10, formant=60, move=45), air(1, 25, 85, 5, 6000, attack=20, decay=800, sustain=40, release=400, level=-8), blend(42), hall(40, 65, 5, 25, 5500), drift(2, 6, 12)))
add("Formant", "Pitched Up Hook", merge(vox(vowel=10, formant=85, move=50, octave=1), hall(30, 55, 4, 20, 6000), delay(30, "1/8", 40, 40), drift(2, 6, 10)))
add("Formant", "Low Throat", merge(vox(vowel=85, formant=25, move=25, octave=-1, attack=40, sustain=85, release=900), hall(50, 80, 7, 40, 4000), chorus(25, 0.3, 50), drift(2, 8, 12)))
add("Formant", "Stutter Voice", merge(vox(vowel=30, formant=60, move=30, sustain=90, release=300), lfo2(80, "1/16", "SQUARE"), delay(20, "1/8.", 40, 45), hall(35, 60, 4.5, 20, 5000), drift(1, 4, 8)))
add("Formant", "Reverse Chop", merge(vox(vowel=25, formant=55, move=40), hall(40, 70, 5.5, 25, 5000), rvs(45, 700), drift(2, 6, 10)))
add("Formant", "Vapor Vocal", merge(vox(vowel=40, formant=45, move=35, sustain=80, release=600), chorus(35, 0.3, 55), wobble(30, 35), tape(35, 10, 20, 45), hall(40, 65, 5, 25, 4500), atmos("TAPE", 35), drift(3, 8, 10)))
add("Formant", "Ee Glide Lead", merge(vox(vowel=50, formant=60, move=20, sustain=95, release=500), mono(120), hall(35, 60, 4.5, 25, 5500), delay(20, "1/8.", 40, 45), drift(2, 4, 6)))
add("Formant", "Choir Of One", merge(vox(vowel=70, formant=50, move=15, attack=60, sustain=100, release=1500), chorus(40, 0.25, 60), hall(55, 85, 8, 45, 4500), drift(3, 8, 15, 0.2)))
add("Formant", "Radio Formant", merge(vox(vowel=20, formant=40, move=40, cutoff=3500), tape(50, 40, 20, 60), wobble(20, 50), hall(28, 45, 3, 15, 3500), atmos("STATIC", 45), drift(3, 6, 8)))
add("Formant", "Short Vowel", merge(vox(vowel=30, formant=58, move=100, decay=350, sustain=0, release=250), delay(35, "1/8.", 42, 45), hall(30, 55, 4, 20, 5500), drift(1, 4, 10)))
add("Formant", "Halo Vox", merge(vox(vowel=15, formant=65, move=30, attack=60, sustain=85, release=900), grain(1, 40, 50, 60, attack=200, level=-6), blend(40), hall(50, 80, 7, 40, 6000), shim(25), drift(2, 6, 15)))

# TEXTURES (14): Körner, Wolken, Geräusche
add("Textures", "Starfield", merge(grain(density=25, size=20, spread=70), hall(50, 80, 7, 40, 6500), delay(25, "1/8.", 45, 40), drift(2, 6, 20)))
add("Textures", "Dust Cloud", merge(grain(density=85, size=80, spread=30, cutoff=6000), tape(30, 5, 20, 45), hall(45, 70, 6, 30, 4500), atmos("VINYL", 35), drift(3, 10, 15)))
add("Textures", "Frozen Light", merge(grain(density=60, size=70, spread=55, attack=400), hall(60, 90, 10, 45, 6500), shim(30), drift(2, 6, 20)))
add("Textures", "Glitch Rain", merge(grain(density=70, size=5, spread=80), delay(25, "1/16", 40, 40), hall(40, 65, 5, 25, 5500), atmos("RAIN", 50), drift(2, 6, 25)))
add("Textures", "Night Drone", merge(pad(0, 30, 50, 1800, octave=-1, attack=1500, release=4000), grain(1, 40, 75, 50, cutoff=6000, attack=800, level=-6), blend(45), hall(55, 85, 9, 40, 3800), drift(3, 15, 20, 0.15)))
add("Textures", "Wind Over City", merge(pad(0, 20, 45, 1300, attack=1200, release=2500), hall(45, 75, 7, 35, 3500), tape(20, 0, 10, 40), atmos("WIND", 60), drift(4, 20, 20, 0.2)))
add("Textures", "Haunted Radio", merge(grain(density=55, size=35, spread=60, cutoff=4500), tape(45, 35, 20, 55), wobble(35, 40), hall(40, 70, 6, 30, 3800), atmos("STATIC", 55), drift(5, 10, 15, 0.4)))
add("Textures", "Ice Particles", merge(grain(density=45, size=10, spread=90, octave=1), delay(30, "1/16", 50, 35), hall(45, 75, 6.5, 30, 7000), drift(2, 6, 25)))
add("Textures", "Breathing Walls", merge(air(0, 40, 90, 5, 4500, attack=900, release=2500), grain(1, 35, 70, 40, attack=600, level=-8), blend(45), lfo2(30, rate=0.18, shape="SINE"), hall(50, 80, 7, 40, 4000), drift(2, 10, 15)))
add("Textures", "Satellite Signals", merge(grain(density=35, size=30, spread=100), wobble(40, 30), delay(28, "1/4.", 55, 50), hall(45, 75, 7, 40, 5000), drift(4, 8, 20, 0.3)))
add("Textures", "Underwater Lights", merge(grain(density=60, size=65, spread=45, cutoff=1500, reso=30), lfo1(30, rate=0.15), hall(55, 85, 8, 40, 3000), drift(2, 10, 15)))
add("Textures", "Ashfall", merge(grain(density=50, size=60, spread=20, cutoff=6500), tape(40, 30, 25, 55), hall(45, 70, 6, 30, 4000), atmos("VINYL", 45), drift(4, 10, 12, 0.35)))
add("Textures", "Choir Particles", merge(grain(density=55, size=50, spread=50), air(1, 20, 35, 25, 4000, attack=600, level=-6), blend(48), hall(50, 80, 7, 40, 5000), drift(2, 8, 15)))
add("Textures", "Endless Night", merge(pad(0, 25, 60, 2200, attack=2000, release=3000), air(1, 60, 45, 15, 3000, attack=1500, release=2500, level=-8), hall(60, 92, 9, 60, 3200), atmos("WIND", 35), drift(3, 15, 25, 0.1)))

# FUTURE (12): experimentell
add("Future", "Sound Of Tomorrow", merge(vox(vowel=20, formant=70, move=60), bell(1, 55, 3, 35, 9000, octave=1, decay=3500, release=1500, level=-10), blend(45), lfo2(40, "1/16", "SQUARE"), delay(22, "1/8.", 42, 40), hall(40, 70, 5.5, 25, 6000), shim(15), drift(2, 6, 12)))
add("Future", "Hologram Keys", merge(keys(tone=60, dec=10, warm=15), grain(1, 55, 15, 80, attack=10, level=-6), blend(45), delay(22, "1/16", 40, 40), wobble(30, 45), hall(40, 70, 5.5, 25, 6000), drift(2, 6, 15)))
add("Future", "Neon Prayer", merge(vox(vowel=70, formant=55, move=20, attack=200, sustain=95, release=1200), pad(1, 52, 55, 3000, attack=400, level=-10), blend(45), chorus(30, 0.3, 50), hall(50, 80, 7, 40, 5000), rvs(30, 800), drift(2, 8, 12)))
add("Future", "Zero Gravity", merge(pad(0, 85, 70, 3500, attack=700), grain(1, 40, 40, 70, level=-8), blend(45), lfo1(35, div="1/8", shape="RANDOM"), hall(60, 90, 10, 45, 5000), drift(3, 10, 25)))
add("Future", "Data Rain", merge(pluck(0, 25, 12, 1.8, 11000, octave=1), grain(1, 30, 8, 85, level=-6), blend(45), lfo2(50, "1/16T", "SQUARE"), delay(25, "1/16", 45, 40), hall(40, 65, 5, 25, 6500), atmos("RAIN", 40), drift(1, 4, 15)))
add("Future", "Mirror World", merge(bell(0, 50, 3, 55, 8000), vox(1, 25, 60, 40, level=-6), blend(48), rvs(45, 900), delay(20, "1/4.", 45, 50), wobble(25, 35), hall(45, 75, 6, 30, 5000), drift(3, 8, 12)))
add("Future", "Pulse Of The City", merge(pad(0, 95, 35, 3000, attack=5, decay=1500, sustain=80, release=400, fenv=30, fatt=1, fdec=400, fsus=30, frel=300), lfo2(90, "1/8", "SQUARE"), delay(25, "1/8.", 45, 45), hall(35, 60, 4.5, 20, 4500), atmos("STATIC", 30), drift(2, 8, 10)))
add("Future", "Liquid Chrome", merge(keys(tone=90, dec=8, warm=8), bell(1, 70, 2.5, 25, 11000, octave=1, decay=2500, release=1000, level=-12), blend(45), chorus(50, 0.4, 60), lfo1(25, div="1/4"), hall(40, 70, 5.5, 25, 7000), shim(20), drift(1, 6, 12)))
add("Future", "Glitch Angel", merge(vox(vowel=15, formant=90, move=50), grain(1, 60, 5, 90, level=-6), blend(45), lfo2(60, "1/16", "RANDOM"), tape(40, 35, 15, 45), hall(40, 70, 5.5, 25, 6000), drift(3, 6, 20)))
add("Future", "Orbit", merge(grain(density=50, size=60, spread=65), air(1, 30, 40, 20, 4500, attack=800, level=-8), blend(48), lfo1(40, div="1/1", shape="TRIANGLE"), delay(22, "1/4.", 50, 50), hall(65, 95, 12, 55, 5000), drift(2, 8, 25, 0.2)))
add("Future", "Synthetic Tears", merge(vox(vowel=60, formant=65, move=25, sustain=95, release=600), air(1, 60, 40, 30, 4500, attack=150, release=700, level=-10), blend(42), mono(200), delay(22, "1/8.", 45, 50), hall(45, 75, 6, 30, 5000), drift(2, 6, 8)))
add("Future", "Afterlife Signal", merge(keys(tone=45, dec=12, warm=30), vox(1, 0, 55, 50, level=-8), blend(45), rvs(35, 700), tape(30, 15, 20, 45), hall(45, 75, 6, 30, 4500), atmos("STATIC", 35), drift(3, 8, 12)))

# Makro-Ergänzungen (zusätzlich zur Standard-Tabelle)
EXTRA_MACROS = {
    "Satellite Drift": {"motion": {"lfo1_depth": [0.35, 1.0]}},
    "Haze Machine": {"motion": {"lfo2_depth": [0.3, 1.2]}},
    "Signal Lost": {"grit": {"lfo2_depth": [0.3, 1.0]}},
    "Grey Cathedral": {"space": {"shim_mix": [0.25, 1.3]}},
    "Frozen Choir": {"space": {"shim_mix": [0.25, 1.3]}},
    "Northern Window": {"space": {"shim_mix": [0.2, 1.3]}},
    "Distant Buoy": {"space": {"rvs_mix": [0.25, 1.4]}},
    "Vapor Hymn": {"space": {"rvs_mix": [0.25, 1.4]}},
}

def existing_file(name):
    """Datei eines schon vorhandenen Presets (Nummern bleiben stabil, auch wenn andere entfernt wurden)."""
    import glob
    for fn in glob.glob(os.path.join(OUT, "*.json")):
        if json.load(open(fn))["name"] == name:
            return fn
    return None

def slug(s):
    return re.sub(r"[^a-z0-9]+", "_", s.lower()).strip("_")

def main():
    # Nummerierung: Schritt-1-Presets belegen 01..06 bei Bells und Plucks
    start = {"Bells": 7, "Plucks": 7}
    counters = {}
    written = 0
    removed = {l.strip() for l in open(os.path.join(os.path.dirname(__file__), 'removed_presets.txt')) if l.strip() and not l.startswith('#')}
    for cat, name, params, macros in P:
        if name in removed:
            continue
        n = counters.get(cat, start.get(cat, 1))
        counters[cat] = n + 1
        doc = {"name": name, "category": cat, "params": params}
        extra = {k: dict(v) for k, v in EXTRA_MACROS.get(name, {}).items()}
        # Dunkle Klänge: MOOD darf sie dunkler machen, aber nicht verschwinden lassen
        for pre in ("a_", "b_"):
            if pre == "b_" and not params.get("b_on"):
                continue
            cut = params.get(pre + "cutoff")
            if cut is not None and cut < 3200:
                depth = 0.14 if cut < 1200 else (0.18 if cut < 2000 else 0.22)
                extra.setdefault("mood", {})[pre + "cutoff"] = [depth, 1.1]
            if params.get(pre + "engine") == "AIR" and params.get(pre + "airVowel", 30) >= 55:
                extra.setdefault("mood", {})[pre + "airVowel"] = [-0.15, 1.0]
        if extra:
            doc["macros"] = extra
        fn = existing_file(name) or os.path.join(OUT, f"{cat.lower()}_{n:02d}_{slug(name)}.json")
        if os.path.exists(fn):                       # abgeglichene Pegel behalten
            old = json.load(open(fn))["params"]
            for k in ("a_level", "b_level"):
                if k in old and (k == "a_level" or params.get("b_on")):
                    params[k] = old[k]
        with open(fn, "w") as f:
            json.dump(doc, f, indent=2)
            f.write("\n")
        written += 1
    print(f"{written} presets written")

if __name__ == "__main__":
    main()
