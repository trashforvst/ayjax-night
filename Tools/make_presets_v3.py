#!/usr/bin/env python3
"""Neue Werkspresets für v3 (TINE-E-Piano, WARP-Effekte, Pitch-Hüllkurve).

Regel: jedes Preset muss sich klar von allen anderen unterscheiden - auch wenn man an den Hauptreglern dreht
(geprüft mit `NightTests --similarity`). Deshalb unterscheiden sich die Klänge im Aufbau (Anschlag, Rhythmus,
Tonhöhen-Bewegung, unharmonische Effekte, Breite, Rauschen), nicht nur in Filter und Hall.

    python3 Tools/make_presets_v3.py
"""
import json, os, glob
from make_presets import (hall, tape, drift, delay, chorus, wobble, layer, merge, bell, pluck, pad, air, keys, vox, grain,
                          atmos, blend, shim, rvs, mono, lfo1, lfo2, slug, existing_file, OUT)

def tine(L=0, tone=45, bark=35, dec=6, cutoff=14000, release=450, **kw):
    return layer(L, "TINE", tineTone=tone, tineBark=bark, tineDecay=dec, cutoff=cutoff, attack=1, decay=20000, sustain=100,
                 release=release, fenvAmt=0, keytrack=0, **kw)

def warp(kind, amount=50, mix=50, div=None, rate=None):
    d = {"warp_type": kind, "warp_amount": amount, "warp_mix": mix}
    if rate is not None:
        d.update({"warp_sync": False, "warp_rate": rate})
    else:
        d.update({"warp_sync": True, "warp_div": div or "1/8"})
    return d

def dry():
    return {"rev_mix": 6, "rev_size": 20, "rev_decay": 0.8}

def notape():
    return {"tape_on": False}

P = []
def add(cat, name, params, macros=None):
    P.append((cat, name, params, macros))

# ------------------------------------------------------------------------------------------------
# KEYS: E-Piano mit Zungen (TINE) und präparierte / besondere Klaviere
add("Keys", "Velvet Tines", merge(tine(tone=45, bark=40, dec=7), chorus(30, 0.4, 45), hall(18, 30, 1.8, 10, 6000), tape(12, 0, 6, 25), drift(1, 3, 4)))
add("Keys", "Bark At Midnight", merge(tine(tone=75, bark=100, dec=5, octave=-1), warp("PHASER", 55, 70, rate=0.35), tape(60, 0, 10, 30), hall(14, 30, 1.4, 8, 5000), drift(1, 3, 4)))
add("Keys", "Dream Tines", merge(tine(tone=18, bark=8, dec=10, cutoff=5200, release=1600), chorus(55, 0.25, 70), delay(24, "1/4", 45, 60), hall(55, 85, 7, 40, 4200), shim(18), drift(3, 8, 15)))
add("Keys", "Shiver Tines", merge(tine(tone=70, bark=70, dec=6, octave=1), warp("AUTOPAN", 100, 100, "1/16"), dry(), tape(45, 0, 5, 15), drift(0, 0, 0)))
add("Keys", "Lofi Tines", merge(tine(tone=30, bark=40, dec=5, cutoff=2600), tape(55, 35, 35, 65), wobble(45, 30), hall(26, 45, 2.5, 20, 3000), atmos("VINYL", 55), drift(6, 10, 6, 0.4)))
add("Keys", "Glass Tine Bell", merge(tine(tone=95, bark=20, dec=4), bell(1, 70, 1.6, 15, 12000, octave=1, decay=1800, release=900, level=-14), blend(42), hall(34, 60, 4, 20, 8000), delay(16, "1/8.", 40, 30), drift(1, 4, 12)))
add("Keys", "Tine Stutter", merge(tine(tone=55, bark=45, dec=8), warp("STUTTER", 55, 100, "1/16"), delay(14, "1/8", 30, 40), hall(20, 40, 2, 10, 6000), drift(1, 3, 6)))
add("Keys", "Underwater Tines", merge(tine(tone=25, bark=30, dec=9, cutoff=900, octave=-1), warp("PHASER", 85, 80, rate=0.6), chorus(60, 0.18, 90), wobble(60, 15), hall(48, 75, 6, 30, 2200), drift(4, 15, 15, 0.2)))
add("Keys", "Rewind Tines", merge(tine(tone=40, bark=35, dec=7, pitchEnv=-12, pitchTime=700), rvs(60, 900), hall(40, 65, 4.5, 25, 5000), delay(18, "1/4.", 40, 50), drift(2, 5, 10)))
add("Keys", "Prepared Piano", merge(keys(tone=70, dec=2.5, warm=15), warp("RING", 40, 45, rate=0.2), hall(16, 30, 1.6, 8, 7000), drift(0, 2, 4)))
add("Keys", "Felt Resonator", merge(keys(tone=12, dec=16, warm=55, cutoff=6000), warp("COMB", 72, 65, rate=0.1), hall(46, 70, 6, 30, 4000), tape(14, 0, 8, 25), drift(2, 5, 10)))
add("Keys", "Close Mic Piano", merge(keys(tone=82, dec=10, warm=6), dry(), notape(), drift(0, 0, 0)))
add("Keys", "Drop Keys", merge(keys(tone=25, dec=8, warm=40, pitchEnv=-12, pitchTime=320), wobble(35, 30), delay(22, "1/8.", 42, 50), hall(30, 55, 3.2, 15, 5000), tape(30, 0, 14, 40), drift(3, 5, 8)))

# PADS
add("Pads", "Phase Cathedral", merge(pad(0, 100, 75, 9000, attack=1500, release=4000, octave=1), warp("PHASER", 95, 100, rate=0.3), hall(60, 90, 9, 40, 6000), drift(2, 6, 18, 0.15)))
add("Pads", "Spiral Staircase", merge(pad(0, 30, 60, 5000, attack=300), warp("SHIFT", 35, 100), lfo2(88, "1/4", "TRIANGLE"), delay(26, "1/8.", 60, 45), hall(45, 75, 6, 25, 6000), drift(1, 4, 12)))
add("Pads", "Gated Halo", merge(air(0, 60, 20, 15, 7000, attack=150, sustain=95, octave=1), lfo2(100, "1/8", "SQUARE"), shim(30), hall(25, 50, 3, 10, 6000), drift(1, 4, 15)))
add("Pads", "Resonant Fog", merge(air(0, 40, 60, 10, 6000, attack=900), warp("COMB", 66, 95, rate=0.05), lfo1(25, div="1/2", shape="RANDOM"), hall(50, 80, 7, 35, 4000), drift(2, 8, 10)))
add("Pads", "Sub Swell", merge(pad(0, 10, 20, 1700, attack=2500, sustain=100, release=3500, octave=-1, fenv=0), warp("AUTOPAN", 85, 100, "1/2"), rvs(60, 1500), hall(30, 60, 5, 30, 2500), drift(1, 3, 5)))
add("Pads", "Ring Fog", merge(pad(0, 40, 55, 3000, attack=1000), warp("RING", 76, 90, rate=0.1), hall(55, 85, 8, 40, 3500), wobble(20, 25), drift(3, 8, 12)))
add("Pads", "Gravity Drop", merge(pad(0, 90, 70, 7000, attack=600, pitchEnv=24, pitchTime=3000), hall(65, 95, 11, 50, 5000), shim(15), drift(2, 5, 20)))

# VOX
add("Formant", "Robot Choir", merge(vox(vowel=25, formant=45, move=15, sustain=90, release=500), warp("RING", 30, 55, rate=0.3), hall(35, 60, 4, 20, 5000), delay(18, "1/8", 40, 45), drift(1, 3, 10)))
add("Formant", "Formant Spiral", merge(vox(vowel=60, formant=60, move=30, attack=40, sustain=95, release=900), warp("SHIFT", 36, 85), hall(45, 75, 6, 30, 5500), drift(2, 5, 15)))
add("Formant", "Vowel Machine", merge(vox(vowel=10, formant=70, move=45, decay=1500, sustain=85, release=200), warp("STUTTER", 75, 100, "1/16"), delay(20, "1/16", 35, 40), hall(28, 50, 3, 12, 6000), drift(1, 2, 6)))
add("Formant", "Throat Drop", merge(vox(vowel=80, formant=18, move=10, attack=4, decay=700, sustain=60, release=400, pitchEnv=12, pitchTime=160), tape(35, 10, 12, 35), hall(30, 55, 3.5, 20, 4500), drift(1, 4, 8)))
add("Formant", "Vowel Siren", merge(vox(vowel=75, formant=45, move=10, attack=20, sustain=100, release=700, pitchEnv=24, pitchTime=1400), mono(300), delay(26, "1/4.", 50, 50), hall(45, 75, 6, 30, 6000), drift(1, 3, 6)))
add("Formant", "Dark Angel", merge(vox(vowel=100, formant=32, move=25, attack=1500, sustain=95, release=1600, octave=-1), warp("PHASER", 70, 100, rate=0.2), rvs(80, 1800), hall(60, 90, 9, 40, 4000), drift(2, 4, 12)))

# TEXTURES
add("Textures", "Broken Satellite", merge(grain(density=35, size=20, spread=60), warp("RING", 65, 85, rate=0.6), tape(40, 30, 20, 45), hall(40, 65, 5, 25, 5000), atmos("STATIC", 50), drift(4, 10, 20)))
add("Textures", "Metal Rain", merge(grain(density=95, size=16, spread=40, cutoff=14000), warp("COMB", 88, 90, rate=0.2), hall(35, 60, 4, 15, 7000), drift(1, 4, 25)))
add("Textures", "Spectral Smear", merge(grain(density=80, size=60, spread=25, attack=900, release=4000), warp("SHIFT", 25, 90), hall(70, 95, 14, 60, 4500), drift(2, 6, 25, 0.15)))
add("Textures", "Stutter Dust", merge(grain(density=55, size=35, spread=50), warp("STUTTER", 85, 100, "1/16T"), delay(18, "1/16", 40, 40), hall(30, 55, 3.5, 15, 6000), atmos("VINYL", 40), drift(2, 5, 15)))
add("Textures", "Wind Organ", merge(air(0, 20, 95, 30, 9000, attack=1200), warp("COMB", 45, 85, rate=0.08), hall(55, 85, 8, 40, 5000), atmos("WIND", 50), drift(3, 10, 20, 0.2)))
add("Textures", "Glass Insects", merge(grain(density=90, size=4, spread=80, cutoff=16000, octave=1), warp("AUTOPAN", 80, 100, rate=7), hall(25, 45, 2.5, 10, 9000), drift(0, 2, 30)))

# BELLS
add("Bells", "Ritual Ring", merge(bell(bright=40, dec=5, inh=20, cutoff=9000, decay=6000, release=2500), warp("RING", 80, 85, rate=0.15), hall(45, 75, 6, 30, 5500), drift(1, 3, 8)))
add("Bells", "Rising Bells", merge(bell(bright=55, dec=3.5, inh=35, cutoff=9500, pitchEnv=-24, pitchTime=900), delay(28, "1/16", 60, 35), hall(40, 70, 5, 25, 7000), drift(1, 4, 15)))
add("Bells", "Tine And Bell", merge(bell(bright=35, dec=4, inh=60, cutoff=12000, octave=2), tine(1, tone=70, bark=85, dec=5, level=-4), blend(70), hall(34, 60, 4, 20, 6000), warp("AUTOPAN", 70, 100, "1/8"), drift(1, 4, 10)))

# PLUCKS
add("Plucks", "Comb Harp", merge(pluck(damp=15, pick=15, dec=3, cutoff=13000), warp("COMB", 95, 95, rate=0.15), hall(38, 65, 4.5, 20, 6500), delay(16, "1/8.", 40, 40), drift(1, 3, 15)))
add("Plucks", "Stutter Pluck", merge(pluck(damp=35, pick=25, dec=1.5, cutoff=9000), warp("STUTTER", 88, 100, "1/16T"), delay(20, "1/8", 35, 45), hall(24, 45, 2.5, 10, 6000), drift(1, 2, 8)))
add("Plucks", "Shifted Koto", merge(pluck(damp=30, pick=10, dec=2.5, cutoff=10000), warp("SHIFT", 92, 85), delay(25, "1/4.", 45, 50), hall(35, 60, 4, 20, 5500), drift(1, 3, 12)))
add("Plucks", "Laser Pluck", merge(pluck(damp=15, pick=20, dec=1.2, cutoff=14000, pitchEnv=24, pitchTime=45), delay(30, "1/8.", 50, 35), hall(28, 50, 3, 10, 8000), drift(0, 2, 10)))
add("Plucks", "Rubber Band", merge(pluck(damp=55, pick=45, dec=1.8, cutoff=5000, pitchEnv=-5, pitchTime=160), warp("PHASER", 40, 60, "1/4"), tape(30, 0, 10, 35), hall(18, 35, 1.8, 8, 4500), drift(1, 3, 6)))

# LEADS
add("Leads", "Ring Lead", merge(pad(0, 60, 15, 6000, attack=8, decay=800, sustain=90, release=250, fenv=20, fatt=1, fdec=500, fsus=40, frel=300), warp("RING", 55, 40, rate=0.4), mono(90), delay(22, "1/8.", 45, 40), hall(22, 40, 2.5, 10, 6000), drift(1, 3, 4)))
add("Leads", "Formant Lead", merge(vox(vowel=0, formant=100, move=0, attack=10, sustain=100, release=300, octave=1), mono(60), lfo1(45, div="1/16", shape="RANDOM"), delay(18, "1/16", 40, 45), dry(), drift(1, 3, 6)))
add("Leads", "Laser Whistle", merge(air(0, 75, 10, 50, 8000, attack=20, release=400, octave=1, pitchEnv=24, pitchTime=220), mono(60), delay(28, "1/16", 60, 35), hall(30, 55, 3.5, 15, 7000), drift(1, 2, 4)))

# FUTURE: experimentell
add("Future", "Tomorrow Signal", merge(grain(0, 50, 40, 90), tine(1, tone=60, bark=40, dec=8, level=-4), blend(35), warp("SHIFT", 45, 80), rvs(50, 700), hall(45, 75, 6, 30, 6000), drift(2, 5, 15)))
add("Future", "Quantum Keys", merge(keys(tone=70, dec=6, warm=10, octave=1), warp("STUTTER", 85, 100, "1/16"), lfo1(45, div="1/16", shape="RANDOM"), delay(20, "1/16T", 50, 35), hall(30, 55, 3.5, 15, 7500), drift(1, 3, 25)))
add("Future", "Hologram Choir", merge(air(0, 50, 30, 20, 6000, attack=400, octave=1), vox(1, 70, 75, 20, attack=200, sustain=95, release=1200, level=-4, octave=1), blend(70), warp("PHASER", 100, 100, rate=0.5), shim(40), hall(60, 90, 9, 40, 6500), drift(2, 5, 20)))
add("Future", "Neural Rain", merge(pluck(damp=25, pick=10, dec=1.5, cutoff=11000, octave=1), warp("STUTTER", 50, 100, "1/16"), lfo1(25, div="1/16", shape="RANDOM"), atmos("RAIN", 55), hall(35, 60, 4, 15, 6500), delay(18, "1/16T", 40, 40), drift(1, 3, 20)))
add("Future", "Crushed Angel", merge(vox(vowel=95, formant=30, move=30, attack=60, sustain=90, release=800, octave=1, pitchEnv=-5, pitchTime=100), tape(70, 88, 20, 40), warp("AUTOPAN", 90, 100, "1/16"), hall(30, 55, 3.5, 15, 5000), drift(2, 4, 10)))
add("Future", "Time Freeze", merge(grain(density=78, size=85, spread=10, attack=2000, release=5000), rvs(55, 1800), shim(30), hall(75, 98, 16, 80, 6000), drift(1, 3, 25, 0.1)))
add("Future", "Bloom Gate", merge(bell(0, 45, 3, 45, 8500, octave=1), vox(1, 50, 25, 30, attack=300, sustain=90, release=1000, level=-8, octave=-1), blend(50), lfo2(95, "1/8T", "SQUARE"), delay(20, "1/4.", 45, 45), hall(45, 75, 6, 30, 5500), drift(2, 5, 12)))
add("Future", "Pitch Ghost", merge(tine(tone=35, bark=20, dec=12, pitchEnv=-24, pitchTime=1500), air(1, 60, 40, 30, 4000, attack=1500, level=-10), blend(45), hall(55, 85, 8, 40, 4500), wobble(20, 25), drift(3, 6, 15)))

# LAYERS
add("Layers", "Tine Choir", merge(tine(tone=40, bark=25, dec=8, octave=-1), air(1, 80, 35, 20, 5000, attack=900, level=-6, octave=1), blend(65), hall(45, 75, 6, 30, 5000), drift(2, 5, 12)))
add("Layers", "Pluck Over Comb Pad", merge(pluck(damp=30, pick=20, dec=2.5, cutoff=9000), pad(1, 30, 50, 2500, attack=1500, level=-6), blend(60), warp("COMB", 45, 60, rate=0.1), hall(45, 75, 6, 30, 5000), drift(2, 5, 12)))
add("Layers", "Piano Particles", merge(keys(tone=85, dec=2, warm=10, octave=1), grain(1, 70, 12, 70, attack=5, release=1500, level=-6), blend(40), delay(30, "1/16", 60, 30), hall(40, 70, 5, 20, 8000), drift(1, 3, 25)))

def main():
    taken = {}
    for fn in glob.glob(os.path.join(OUT, "*.json")):
        base = os.path.basename(fn)
        cat = base.split("_")[0]
        taken[cat] = max(taken.get(cat, 0), int(base.split("_")[1]))
    written = 0
    names = set()
    for cat, name, params, macros in P:
        assert name not in names, name
        names.add(name)
        fn = existing_file(name)
        if fn is None:
            n = taken.get(cat.lower(), 0) + 1
            taken[cat.lower()] = n
            fn = os.path.join(OUT, f"{cat.lower()}_{n:02d}_{slug(name)}.json")
        else:
            old = json.load(open(fn))["params"]
            for k in ("a_level", "b_level"):
                if k in old and (k == "a_level" or params.get("b_on")):
                    params[k] = old[k]
        doc = {"name": name, "category": cat, "params": params}
        if macros:
            doc["macros"] = macros
        with open(fn, "w") as f:
            json.dump(doc, f, indent=2)
            f.write("\n")
        written += 1
    print(f"{written} presets written")

if __name__ == "__main__":
    main()
