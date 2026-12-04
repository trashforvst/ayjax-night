#!/usr/bin/env python3
"""Neue Werkspresets (v5): Schichten mit Rollen, LOW CUT gegen Matsch, CLICK für einen definierten Anschlag,
Anschlag -> Helligkeit, freie (nicht taktgebundene) Bewegung. Regeln: Docs/SOUNDDESIGN.md.

Schreibt nur Startwerte. Danach Pegel abgleichen (level_presets.py) und prüfen:
  ./build/NightTests --quality        (Klangqualität)
  ./build/NightTests --similarity     (keine Doppelten)
Aufruf: python3 Tools/make_presets_v5.py [--only NAME ...]
Die Klänge (Sound A/B) jedes Presets werden mitgeschrieben, damit die Karten ihren Namen zeigen.
"""
import json, os, re, sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
FACT = os.path.join(ROOT, "Source", "presets", "factory")
SRC = os.path.join(ROOT, "Source", "presets", "sources")

# Sound B hat andere Standardwerte als Sound A (Params.cpp): beim Schreiben eines Klangs aus B ausdrücklich eintragen
B_DEFAULTS = {"engine": "PAD", "cutoff": 6000.0, "fenvAmt": 10.0, "attack": 600.0, "decay": 2000.0, "release": 2500.0,
              "fattack": 800.0, "fdecay": 3000.0, "fsustain": 40.0, "frelease": 2500.0}
A_DEFAULTS = {"engine": "BELL", "cutoff": 9000.0, "fenvAmt": 20.0, "attack": 1.0, "decay": 1500.0, "release": 1500.0,
              "fattack": 1.0, "fdecay": 700.0, "fsustain": 0.0, "frelease": 900.0}

# sauberer Ausgangspunkt: wenig Band, kein Rauschen, mäßiger Raum
BASE = {
    "tape_on": True, "tape_drive": 10, "tape_noise": 0, "tape_crush": 0, "tape_tone": 15,
    "wob_on": True, "wob_depth": 0,
    "cho_on": True, "cho_mix": 0, "cho_rate": 0.35, "cho_depth": 45,
    "dly_on": True, "dly_mix": 0, "dly_sync": True, "dly_div": "1/8.", "dly_feedback": 30, "dly_tone": 50,
    "rev_on": True, "rev_mix": 20, "rev_size": 50, "rev_decay": 2.5, "rev_predelay": 20, "rev_damp": 5000,
    "shim_mix": 0, "rvs_mix": 0, "warp_type": "OFF", "atmos_type": "OFF",
    "drift_rate": 0.3, "drift_pitch": 3, "drift_cutoff": 8, "drift_pan": 0,
    "lfo1_depth": 0, "lfo2_depth": 0, "velSens": 70, "width": 100,
}

def layer(**kw):
    return kw

PRESETS = [
    # Klavier mit Glas: Hammer-Klavier als Körper, Glocke eine Oktave höher nur in den Höhen (LOW CUT), kurzer Anschlag
    dict(name="Crystal Keys", category="Keys", file="keys_05_crystal_keys", srcA=("Piano", "Crystal Piano"), srcB=("Bells", "Glass Overtone"),
         fx=dict(cho_mix=18, rev_mix=24, rev_size=55, rev_decay=2.8, width=110, tape_drive=8, dly_mix=12, dly_div="1/8.", dly_tone=35),
         a=layer(engine="KEYS", keysTone=85, keysWarm=0, keysDecay=4, cutoff=1500, keytrack=60, reso=0, fenvAmt=0,
                 attack=0, decay=20000, sustain=100, release=600, click=25, level=-3),
         b=layer(engine="BELL", octave=1, bellBright=20, bellInharm=8, bellDecay=2.2, cutoff=6000, keytrack=30, reso=5, fenvAmt=0,
                 lowcut=350, attack=0, decay=20000, sustain=100, release=500, fattack=1, fdecay=700, fsustain=0, frelease=900, level=4)),
    # Orgel: hohle Pulswelle + Sinus-Fußlage, Tastenklick, langsam kreisender Lautsprecher (frei laufend, nicht im Takt)
    dict(name="Night Organ", category="Keys", file="keys_06_night_organ", srcA=("Organ", "Hollow Drawbar"), srcB=("Organ", "Sine Drawbar"),
         fx=dict(warp_type="AUTOPAN", warp_sync=False, warp_rate=5.6, warp_amount=35, warp_mix=55, cho_mix=25, cho_rate=0.8, cho_depth=35,
                 tape_drive=30, rev_mix=16, rev_size=40, rev_decay=1.8, velSens=45),
         a=layer(engine="PAD", padMorph=85, padUnison=0, cutoff=2600, keytrack=50, reso=5, fenvAmt=0,
                 attack=3, decay=20000, sustain=100, release=140, click=40, level=-6),
         b=layer(engine="PAD", octave=1, padMorph=0, padUnison=0, cutoff=8000, keytrack=0, reso=5, fenvAmt=0,
                 attack=3, decay=20000, sustain=100, release=140, fattack=1, fdecay=700, fsustain=0, frelease=900, level=-11)),
    # Kornwolke über weichem Körper; Filter wandert frei und langsam, breite Wolke, tiefe Mitte bleibt mono
    dict(name="Particle Haze", category="Pads", file="pads_06_particle_haze", srcA=("Particles", "Haze Cloud"), srcB=None,
         fx=dict(rev_mix=38, rev_size=75, rev_decay=5.5, rev_predelay=40, rev_damp=7000, shim_mix=25, dly_mix=18, dly_div="1/4.",
                 drift_cutoff=15, drift_pan=30, cho_mix=10, width=125, lfo1_shape="SINE", lfo1_sync=False, lfo1_rate=0.12, lfo1_depth=12),
         a=layer(engine="GRAIN", grainDensity=42, grainSize=50, grainSpread=68, cutoff=2600, keytrack=30, reso=8, fenvAmt=0,
                 lowcut=300, attack=500, decay=20000, sustain=100, release=3000, level=-4),
         b=layer(engine="PAD", padMorph=28, padUnison=15, cutoff=274.8, keytrack=47.3, reso=0.3, fenvAmt=0,
                 attack=60, decay=20000, sustain=100, release=1500, fattack=1, fdecay=700, fsustain=0, frelease=900, level=-12)),
    # Streicher: Sägen-Ensemble mit langsam öffnendem Filter, Luft-Schicht (Atem) nur oben, Streicher-Vibrato
    dict(name="Velvet Strings", category="Pads", file="pads_07_velvet_strings", srcA=("Pads", "Velvet Ensemble"), srcB=("Choirs", "Breath Air"),
         fx=dict(cho_mix=30, cho_rate=0.45, cho_depth=55, rev_mix=30, rev_size=65, rev_decay=3.8, rev_predelay=30, vib_depth=8, vib_rate=5.2,
                 drift_pitch=5, width=115),
         a=layer(engine="PAD", padMorph=20, padUnison=60, cutoff=1500, keytrack=55, reso=12, fenvAmt=22, fattack=1500, fdecay=3000, fsustain=50,
                 frelease=2000, attack=650, decay=20000, sustain=100, release=1600, lowcut=140, level=-5),
         b=layer(engine="AIR", octave=1, airVowel=15, airBreath=45, airVibrato=15, cutoff=7000, keytrack=30, reso=5, fenvAmt=0,
                 attack=700, decay=20000, sustain=100, release=1600, lowcut=1500, fattack=1, fdecay=700, fsustain=0, frelease=900, level=-16)),
    # Schlägel auf Glas: klare Glocke mit Anschlag-Klick, kurzer holziger Körper eine Oktave tiefer, Motor-Tremolo (frei)
    dict(name="Glass Mallet", category="Plucks", file="plucks_05_glass_mallet", srcA=("Bells", "Clear Mallet"), srcB=("Plucks", "Wood Body"),
         fx=dict(lfo2_shape="SINE", lfo2_sync=False, lfo2_rate=5.2, lfo2_depth=16, rev_mix=26, rev_size=55, rev_decay=2.4, width=90,
                 dly_mix=10, dly_div="1/8"),
         a=layer(engine="BELL", bellBright=48, bellInharm=4, bellDecay=1.8, cutoff=7000, keytrack=40, reso=5, fenvAmt=0,
                 attack=0, decay=20000, sustain=100, release=700, click=30, level=-4),
         b=layer(engine="PLUCK", octave=-1, pluckDamp=65, pluckPick=50, pluckDecay=1.2, cutoff=2200, keytrack=50, reso=5, fenvAmt=0,
                 attack=0, decay=20000, sustain=100, release=400, lowcut=90, fattack=1, fdecay=700, fsustain=0, frelease=900, level=-12)),
    # sprechende Lead-Stimme: Formant mit Vokal-Gleiten, darunter weiche Säge, Vibrato setzt verzögert ein
    dict(name="Vowel Lead", category="Leads", file="leads_03_vowel_lead", srcA=("Formant", "Talking Vowel"), srcB=None, b_off=True,
         fx=dict(polyMode="MONO", legato=True, glide=110, vib_depth=28, vib_rate=5.3, dly_mix=22, dly_div="1/8.", dly_feedback=30, dly_tone=55,
                 rev_mix=24, rev_size=55, drift_pitch=4, width=70),
         a=layer(engine="FORMANT", voxVowel=25, voxFormant=45, voxMove=55, cutoff=1800, keytrack=40, reso=5, fenvAmt=10, fattack=1, fdecay=600,
                 fsustain=0, frelease=900, attack=12, decay=20000, sustain=100, release=350, level=-4),
         b=layer(engine="PAD", octave=-1, padMorph=30, padUnison=0, cutoff=600, keytrack=50, reso=5, fenvAmt=0,
                 attack=10, decay=20000, sustain=100, release=300, fattack=1, fdecay=700, fsustain=0, frelease=900, level=-13)),
    # Atem-Lead: hauchige Stimme mit eigenem Vibrato, Sinus-Kern, leichter Einschwing-Hauch (CLICK)
    dict(name="Breath Flute", category="Leads", file="leads_04_breath_flute", srcA=("Choirs", "Breath Whistle"), srcB=None,
         fx=dict(polyMode="MONO", legato=True, glide=60, rev_mix=30, rev_size=60, rev_decay=3.2, dly_mix=18, dly_div="1/4", width=80),
         a=layer(engine="AIR", airVowel=70, airBreath=60, airVibrato=30, cutoff=2200, keytrack=30, reso=5, fenvAmt=0,
                 attack=40, decay=20000, sustain=100, release=450, click=10, level=-4),
         b=layer(engine="PAD", padMorph=12, padUnison=0, cutoff=1400, keytrack=60, reso=5, fenvAmt=0,
                 attack=15, decay=20000, sustain=100, release=400, fattack=1, fdecay=700, fsustain=0, frelease=900, level=-11)),
    # Bass in zwei Rollen: Sinus-Sub (mono, tief) + Mitten-Säge mit Filter-Zupfer ohne Tiefen (LOW CUT), kein Hall
    dict(name="Silk Sub", category="Bass", file="bass_01_silk_sub", srcA=("Bass", "Deep Sine"), srcB=("Bass", "Mid Growl"),
         fx=dict(polyMode="MONO", legato=True, glide=50, rev_on=False, rev_mix=0, cho_mix=0, dly_mix=0, tape_drive=28, tape_tone=25, width=0,
                 velSens=60, drift_pitch=1, drift_cutoff=4),
         a=layer(engine="PAD", octave=-1, padMorph=0, padUnison=0, cutoff=400, keytrack=0, reso=5, fenvAmt=0,
                 attack=4, decay=20000, sustain=100, release=160, level=-3),
         b=layer(engine="PAD", padMorph=32, padUnison=0, cutoff=900, keytrack=40, reso=18, fenvAmt=35, fattack=1, fdecay=380, fsustain=15,
                 frelease=300, attack=3, decay=20000, sustain=100, release=150, lowcut=220, click=8, level=-12)),
    # 808-Art: Sinus mit Tonhöhen-Sturz zum Anschlag, langes Ausklingen, Bandsättigung für Obertöne (auch auf kleinen Boxen hörbar)
    dict(name="Night 808", category="Bass", file="bass_02_night_808", srcA=("Bass", "Boom Sine"), srcB=("Bass", "Boom Edge"),
         fx=dict(polyMode="MONO", legato=True, glide=90, rev_on=False, rev_mix=0, cho_mix=0, dly_mix=0, tape_drive=48, tape_tone=20, width=0,
                 drift_pitch=0, drift_cutoff=0),
         a=layer(engine="PAD", octave=-1, padMorph=0, padUnison=0, pitchEnv=7, pitchTime=70, cutoff=600, keytrack=0, reso=5, fenvAmt=0,
                 attack=1, decay=2600, sustain=0, release=300, click=22, level=-2),
         b=layer(engine="PAD", padMorph=18, padUnison=0, pitchEnv=7, pitchTime=70, cutoff=1800, keytrack=30, reso=5, fenvAmt=0,
                 attack=1, decay=1600, sustain=0, release=250, lowcut=300, fattack=1, fdecay=700, fsustain=0, frelease=900, level=-15)),
]

def slug(s):
    return re.sub(r"[^a-z0-9]+", "_", s.lower()).strip("_")

def write_source(fam, name, d, from_b):
    p = {k: v for k, v in d.items() if k not in ("level", "on", "pan")}
    defaults = B_DEFAULTS if from_b else A_DEFAULTS
    if from_b:
        for k, v in B_DEFAULTS.items():
            p.setdefault(k, v)
    p["level"] = d.get("level", 0.0)
    fn = os.path.join(SRC, f"{slug(fam)}_{slug(name)}.json")
    json.dump({"name": name, "family": fam, "params": p}, open(fn, "w"), indent=2)
    open(fn, "a").write("\n")

def main():
    only = set(sys.argv[sys.argv.index("--only") + 1:]) if "--only" in sys.argv else None
    for pr in PRESETS:
        if only and pr["name"] not in only:
            continue
        params = dict(BASE)
        params.update(pr["fx"])
        params["a_on"] = True
        for k, v in pr["a"].items():
            params["a_" + k] = v
        # B: alle Werte ausdrücklich (andere Standardwerte als A)
        params["b_on"] = True
        b = dict(B_DEFAULTS)
        b.update(pr["b"])
        for k, v in b.items():
            params["b_" + k] = v
        doc = {"name": pr["name"], "category": pr["category"], "params": params}
        fn = os.path.join(FACT, pr["file"] + ".json")
        json.dump(doc, open(fn, "w"), indent=2)
        open(fn, "a").write("\n")
        if pr.get("b_off"):
            params = {k: v for k, v in params.items() if not k.startswith("b_")}
            params["b_on"] = False
            doc["params"] = params
            json.dump(doc, open(fn, "w"), indent=2)
            open(fn, "a").write("\n")
        # srcA/srcB = None: der Layer ist genau ein vorhandener Klang (kein neuer nötig)
        if pr["srcA"]:
            write_source(pr["srcA"][0], pr["srcA"][1], pr["a"], False)
        if pr["srcB"] and not pr.get("b_off"):
            write_source(pr["srcB"][0], pr["srcB"][1], b, True)
        print("geschrieben:", pr["name"])

if __name__ == "__main__":
    main()
