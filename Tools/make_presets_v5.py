#!/usr/bin/env python3
"""Neue Werkspresets (v5) - Crystal Keys, Glass Mallet und Breath Flute wurden nach dem Probehören entfernt (Tools/removed_presets.txt)
: Schichten mit Rollen, LOW CUT gegen Matsch, CLICK für einen definierten Anschlag,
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

def src(name, **over):
    """Layer = genau ein vorhandener Klang (für Wiederverwendung; fehlende Werte = Standard von Layer A)."""
    for f in os.listdir(SRC):
        d = json.load(open(os.path.join(SRC, f)))
        if d["name"] == name:
            lay = {k: v for k, v in d["params"].items() if k != "level"}
            for k, v in A_DEFAULTS.items():
                lay.setdefault(k, v)
            lay.update(over)
            return lay
    raise SystemExit("Klang nicht gefunden: " + name)


def layer(**kw):
    return kw

PRESETS = [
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
    # sprechende Lead-Stimme: Formant mit Vokal-Gleiten, darunter weiche Säge, Vibrato setzt verzögert ein
    dict(name="Vowel Lead", category="Leads", file="leads_03_vowel_lead", srcA=("Formant", "Talking Vowel"), srcB=None, b_off=True,
         fx=dict(polyMode="MONO", legato=True, glide=110, vib_depth=28, vib_rate=5.3, dly_mix=22, dly_div="1/8.", dly_feedback=30, dly_tone=55,
                 rev_mix=24, rev_size=55, drift_pitch=4, width=70),
         a=layer(engine="FORMANT", voxVowel=25, voxFormant=45, voxMove=55, cutoff=1800, keytrack=40, reso=5, fenvAmt=10, fattack=1, fdecay=600,
                 fsustain=0, frelease=900, attack=12, decay=20000, sustain=100, release=350, level=-4),
         b=layer(engine="PAD", octave=-1, padMorph=30, padUnison=0, cutoff=600, keytrack=50, reso=5, fenvAmt=0,
                 attack=10, decay=20000, sustain=100, release=300, fattack=1, fdecay=700, fsustain=0, frelease=900, level=-13)),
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
    # MOOD-Abweichung bei verzerrten Säge/Puls-Sounds: SHAPE nicht Richtung Puls schieben (klingt sonst dunkler), Filter weiter öffnen
    # ---- v5b: nach dem Probehören (gefallen: Orgel, Soft Lead, Flächen, Bässe) - mehr Druck, auch aggressiv ----
    # Rage Lead: Säge mit wenig Unison (Verzerrung verträgt keine starke Schwebung), Filter erst zu, dann Band-Verzerrung,
    # Resonanz schärft; Puls eine Oktave tiefer als kehliges Fundament
    dict(name="Rage Lead", category="Leads", file="leads_05_rage_lead", srcA=("Leads", "Rage Saw"), srcB=None, b_off=True,
         macros={"mood": {"a_padMorph": 0.0, "b_padMorph": 0.0, "a_cutoff": [0.3, 1.1], "b_cutoff": [0.3, 1.1]}},
         fx=dict(polyMode="MONO", legato=True, glide=50, tape_drive=80, tape_tone=20, dly_mix=18, dly_div="1/8.", dly_feedback=30,
                 rev_mix=18, rev_size=45, cho_mix=0, width=90, velSens=70, drift_pitch=3),
         a=layer(engine="PAD", padMorph=50, padUnison=0, cutoff=1100, keytrack=50, reso=35, fenvAmt=30, fattack=1, fdecay=350, fsustain=30,
                 frelease=300, attack=3, decay=20000, sustain=100, release=250, level=-4),
         b=layer(engine="PAD", octave=-1, padMorph=85, padUnison=0, cutoff=900, keytrack=40, reso=5, fenvAmt=0,
                 attack=3, decay=20000, sustain=100, release=250, fattack=1, fdecay=700, fsustain=0, frelease=900, level=-8)),
    # Reese: verstimmte Sägen, Tiefpass um 650 Hz ohne Key Track, langsamer freier Filter-LFO (ohne ihn klingt er tot),
    # Verzerrung; Sinus-Sub darunter
    dict(name="Reese Bass", category="Bass", file="bass_03_reese_bass", srcA=("Bass", "Reese Saws"), srcB=None,
         fx=dict(polyMode="MONO", legato=True, glide=40, rev_on=False, rev_mix=0, cho_mix=0, dly_mix=0, tape_drive=65, tape_tone=15, width=30,
                 lfo1_shape="SINE", lfo1_sync=False, lfo1_rate=0.7, lfo1_depth=18, drift_pitch=2),
         a=layer(engine="PAD", octave=-1, padMorph=55, padUnison=30, cutoff=650, keytrack=0, reso=14, fenvAmt=0,
                 attack=3, decay=20000, sustain=100, release=180, level=-4),
         b=layer(engine="PAD", octave=-1, padMorph=0, padUnison=0, cutoff=80.0, keytrack=0, reso=5, fenvAmt=0,
                 attack=8, decay=20000, sustain=100, release=900, level=-6)),
    # harter 808: mehr Tonhöhen-Sturz, kurz, stark verzerrt, Obertöne-Schicht eine Oktave höher
    dict(name="Hard 808", category="Bass", file="bass_04_hard_808", srcA=("Bass", "Hard Boom"), srcB=None, b_off=True,
         fx=dict(polyMode="MONO", legato=True, glide=70, rev_on=False, rev_mix=0, cho_mix=0, dly_mix=0, tape_drive=95, tape_tone=5, width=0,
                 drift_pitch=0, drift_cutoff=0),
         a=layer(engine="PAD", octave=-1, padMorph=35, padUnison=0, pitchEnv=12, pitchTime=45, cutoff=1400, keytrack=0, reso=5, fenvAmt=0,
                 attack=1, decay=1000, sustain=0, release=200, click=18, level=-2),
         b=layer(engine="PAD", octave=1, padMorph=40, padUnison=0, pitchEnv=12, pitchTime=45, cutoff=2500, keytrack=30, reso=5, fenvAmt=0,
                 attack=1, decay=1200, sustain=0, release=200, lowcut=250, fattack=1, fdecay=700, fsustain=0, frelease=900, level=-6)),
    # Rust Pad: dunkle, resonante Sägenwand mit langsamem freiem Phaser und Bandsättigung; Sub als Körper
    dict(name="Rust Pad", category="Pads", file="pads_09_rust_pad", srcA=("Pads", "Rust Saws"), srcB=None,
         macros={"mood": {"a_padMorph": 0.0, "b_padMorph": 0.0, "a_cutoff": [0.45, 1.1], "b_cutoff": [0.45, 1.1]}},
         fx=dict(warp_type="PHASER", warp_sync=False, warp_rate=0.12, warp_amount=50, warp_mix=50, tape_drive=60, tape_tone=30,
                 rev_mix=40, rev_size=70, rev_decay=4.0, drift_cutoff=15, width=115),
         a=layer(engine="PAD", padMorph=55, padUnison=80, cutoff=750, keytrack=40, reso=32, fenvAmt=15, fattack=1500, fdecay=3000, fsustain=60,
                 frelease=1800, attack=500, decay=20000, sustain=100, release=1800, lowcut=150, level=-4),
         b=layer(engine="PAD", octave=-1, padMorph=0, padUnison=0, cutoff=80.0, keytrack=0, reso=5, fenvAmt=0,
                 attack=8, decay=20000, sustain=100, release=900, level=-10)),
    # Square Stab: kurzer, harter Puls-Stich mit Filter-Zupfer und Verzerrung, Glanz eine Oktave höher
    dict(name="Square Stab", category="Plucks", file="plucks_06_square_stab", srcA=("Plucks", "Square Stab"), srcB=("Plucks", "Stab Shine"),
         macros={"mood": {"a_padMorph": 0.0, "b_padMorph": 0.0, "a_cutoff": [0.45, 1.1], "b_cutoff": [0.45, 1.1]}},
         fx=dict(tape_drive=50, tape_tone=20, dly_mix=30, dly_div="1/8.", dly_feedback=35, rev_mix=22, rev_size=50, width=100),
         a=layer(engine="PAD", padMorph=90, padUnison=0, cutoff=1200, keytrack=40, reso=40, fenvAmt=45, fattack=1, fdecay=300, fsustain=0,
                 frelease=200, attack=1, decay=900, sustain=15, release=200, level=-4),
         b=layer(engine="PAD", octave=1, padMorph=50, padUnison=0, cutoff=3000, keytrack=30, reso=5, fenvAmt=0,
                 attack=1, decay=400, sustain=0, release=200, lowcut=500, fattack=1, fdecay=700, fsustain=0, frelease=900, level=-14)),
    # Dirty Organ: übersteuerte Orgel (Band stark), schneller Rotor, kräftiger Tastenklick, 16-Fuß-Sinus darunter
    dict(name="Dirty Organ", category="Keys", file="keys_07_dirty_organ", srcA=("Organ", "Dirty Drawbar"), srcB=("Organ", "Sub Drawbar"),
         macros={"mood": {"a_padMorph": 0.0, "b_padMorph": 0.0, "a_cutoff": [0.45, 1.1], "b_cutoff": [0.45, 1.1]}},
         fx=dict(warp_type="AUTOPAN", warp_sync=False, warp_rate=6.8, warp_amount=45, warp_mix=60, tape_drive=80, tape_tone=30,
                 cho_mix=0, rev_mix=18, rev_size=40, rev_decay=1.6, velSens=45),
         a=layer(engine="PAD", padMorph=15, padUnison=50, cutoff=1500, keytrack=40, reso=30, fenvAmt=0,
                 attack=3, decay=20000, sustain=100, release=120, click=45, level=-6),
         b=layer(engine="PAD", octave=-1, padMorph=0, padUnison=0, cutoff=6000, keytrack=0, reso=5, fenvAmt=0,
                 attack=3, decay=20000, sustain=100, release=120, fattack=1, fdecay=700, fsustain=0, frelease=900, level=-9)),
    # ---- v6: 20 neue Sounds (Richtung: weich/warm wie Orgel, Soft Lead, Flächen, Chöre, Bässe; einige aggressiv) ----
    # Viele Flächen nutzen vorhandene Klänge und unterscheiden sich über Effekte (Comb, Ring, Pumpen, Reverse, Stutter)
    dict(name="Tape Keys", category="Keys", file="keys_08_tape_keys", srcA=("Piano", "Tape Piano"), srcB=None, b_off=True,
         fx=dict(wob_depth=45, wob_rate=30, tape_drive=35, tape_tone=40, cho_mix=15, rev_mix=25, rev_size=50, velSens=60),
         a=layer(engine="KEYS", octave=1, keysTone=50, keysWarm=90, keysDecay=3, cutoff=3000, keytrack=40, reso=0, fenvAmt=0,
                 attack=1, decay=20000, sustain=100, release=500, level=-3)),
    dict(name="Felt Choir", category="Keys", file="keys_09_felt_choir", srcA=None, srcB=("Choirs", "Choir Bed"),
         fx=dict(rev_mix=35, rev_size=70, rev_decay=4.0, cho_mix=10, width=110),
         a=src("Felt Night", level=-3),
         b=layer(engine="AIR", airVowel=10, airBreath=5, airVibrato=20, cutoff=3000, keytrack=30, reso=5, fenvAmt=0,
                 attack=400, decay=20000, sustain=100, release=2000, lowcut=200, fattack=1, fdecay=700, fsustain=0, frelease=900, level=-8)),
    dict(name="Vocal Pad", category="Pads", file="pads_16_vocal_pad", srcA=("Formant", "Vocal Pad"), srcB=None, b_off=True,
         fx=dict(cho_mix=30, cho_rate=0.25, rev_mix=50, rev_size=75, rev_decay=5.0, width=115, drift_cutoff=10),
         a=layer(engine="FORMANT", octave=-1, voxVowel=10, voxFormant=30, voxMove=60, cutoff=2500, keytrack=30, reso=5, fenvAmt=0,
                 attack=700, decay=20000, sustain=100, release=2500, lowcut=80, level=-4)),
    dict(name="Angel Choir", category="Pads", file="pads_10_angel_choir", srcA=("Choirs", "Aah Choir"), srcB=None,
         fx=dict(shim_mix=25, rev_mix=50, rev_size=85, rev_decay=5.5, rev_predelay=30, width=115),
         a=layer(engine="AIR", octave=1, airVowel=5, airBreath=5, airVibrato=25, cutoff=4500, keytrack=30, reso=5, fenvAmt=0,
                 attack=600, decay=20000, sustain=100, release=3000, level=-4),
         b=src("Slow Choir", level=-8)),
    dict(name="Metal Dream", category="Pads", file="pads_11_metal_dream", srcA=("Pads", "Hollow Pulse Pad"), srcB=None, b_off=True,
         macros={"mood": {"a_padMorph": 0.0, "b_padMorph": 0.0, "a_cutoff": [0.3, 1.1]}},
         fx=dict(warp_type="COMB", warp_sync=False, warp_rate=0.2, warp_amount=35, warp_mix=45, rev_mix=40, rev_size=70, rev_decay=4.0, width=110),
         a=layer(engine="PAD", padMorph=100, padUnison=0, cutoff=3000, keytrack=30, reso=5, fenvAmt=0,
                 attack=400, decay=20000, sustain=100, release=2500, lowcut=150, level=-4)),
    dict(name="Pump Pad", category="Pads", file="pads_12_pump_pad", srcA=("Pads", "Sine Swarm"), srcB=None,
         fx=dict(pump_amount=85, pump_div="1/8", rev_mix=20, rev_size=50, cho_mix=10, width=115),
         a=layer(engine="PAD", padMorph=0, padUnison=50, cutoff=1200, keytrack=40, reso=5, fenvAmt=0,
                 attack=30, decay=20000, sustain=100, release=400, level=-4),
         b=src("Sub", level=-10)),
    dict(name="Haunted Pad", category="Pads", file="pads_13_haunted_pad", srcA=None, srcB=None, b_off=True,
         fx=dict(warp_type="RING", warp_sync=False, warp_rate=0.3, warp_amount=40, warp_mix=45, rvs_mix=30, rvs_len=1200, rev_mix=50, rev_size=80, rev_decay=5.0),
         a=src("Moonlit Pad", level=-4)),
    dict(name="Reverse Pad", category="Pads", file="pads_14_reverse_pad", srcA=("Pads", "High Air Pad"), srcB=None, b_off=True,
         fx=dict(rvs_mix=70, rvs_len=1500, rev_mix=45, rev_size=75, rev_decay=4.5, cho_mix=15, width=120),
         a=layer(engine="PAD", octave=1, padMorph=40, padUnison=70, cutoff=2500, keytrack=30, reso=5, fenvAmt=0,
                 attack=1500, decay=20000, sustain=100, release=3000, lowcut=300, level=-4)),
    dict(name="Deep Drone", category="Pads", file="pads_15_deep_drone", srcA=("Particles", "Drone Grains"), srcB=None,
         fx=dict(lfo1_shape="SINE", lfo1_sync=False, lfo1_rate=0.05, lfo1_depth=20, rev_mix=45, rev_size=85, rev_decay=6.0, drift_cutoff=12, width=110),
         a=layer(engine="GRAIN", octave=-1, grainDensity=80, grainSize=90, grainSpread=40, cutoff=2400, keytrack=30, reso=10, fenvAmt=0,
                 attack=2000, decay=20000, sustain=100, release=4000, lowcut=60, level=-4),
         b=src("Sub", level=-10)),
    dict(name="Night Arp", category="Plucks", file="plucks_07_night_arp", srcA=("Plucks", "Night Pluck"), srcB=None, b_off=True,
         fx=dict(arp_on=True, arp_mode="RANDOM", arp_div="1/8T", arp_oct=3, arp_gate=80, dly_mix=25, dly_div="1/4.", dly_feedback=35, rev_mix=50, rev_size=75),
         a=layer(engine="PAD", octave=-1, padMorph=10, padUnison=0, cutoff=600, keytrack=40, reso=8, fenvAmt=30, fattack=1, fdecay=300, fsustain=0, frelease=300,
                 attack=1, decay=900, sustain=0, release=300, level=-4)),
    dict(name="Round Pluck", category="Plucks", file="plucks_08_round_pluck", srcA=("Plucks", "Round Pluck"), srcB=None, b_off=True,
         fx=dict(tape_drive=40, tape_tone=30, dly_mix=20, dly_div="1/8", rev_mix=20, rev_size=45),
         a=layer(engine="PAD", padMorph=15, padUnison=0, cutoff=700, keytrack=40, reso=8, fenvAmt=30, fattack=1, fdecay=200, fsustain=0, frelease=300,
                 attack=1, decay=700, sustain=0, release=300, click=10, level=-4)),
    dict(name="Glitch Choir", category="Plucks", file="plucks_09_glitch_choir", srcA=("Choirs", "Choir Stab"), srcB=None, b_off=True,
         fx=dict(warp_type="STUTTER", warp_sync=True, warp_div="1/16T", warp_amount=70, warp_mix=45, dly_mix=15, dly_div="1/8.", rev_mix=30, rev_size=60),
         a=layer(engine="AIR", airVowel=10, airBreath=5, airVibrato=0, cutoff=3500, keytrack=30, reso=5, fenvAmt=0,
                 attack=1, decay=900, sustain=60, release=400, level=0)),
    dict(name="Vox Chop", category="Plucks", file="plucks_10_vox_chop", srcA=("Formant", "Vox Chop"), srcB=None, b_off=True,
         fx=dict(dly_mix=30, dly_div="1/8.", dly_feedback=35, rev_mix=30, rev_size=55),
         a=layer(engine="FORMANT", voxVowel=50, voxFormant=60, voxMove=80, cutoff=3000, keytrack=30, reso=5, fenvAmt=0,
                 attack=2, decay=450, sustain=15, release=150, lowcut=150, level=0)),
    dict(name="Whistle Lead", category="Leads", file="leads_06_whistle_lead", srcA=None, srcB=None, b_off=True,
         fx=dict(polyMode="MONO", legato=True, glide=180, dly_mix=30, dly_div="1/4.", dly_feedback=45, rev_mix=35, rev_size=65, shim_mix=20, width=90),
         a=src("Sine Drawbar", level=-4)),
    dict(name="Acid Lead", category="Leads", file="leads_07_acid_lead", srcA=("Leads", "Acid Saw"), srcB=None, b_off=True,
         macros={"mood": {"a_padMorph": 0.0, "b_padMorph": 0.0}},
         fx=dict(polyMode="MONO", legato=True, glide=80, tape_drive=60, tape_tone=20, dly_mix=15, dly_div="1/16.", rev_mix=15, rev_size=40),
         a=layer(engine="PAD", padMorph=45, padUnison=0, cutoff=500, keytrack=40, reso=55, fenvAmt=60, fattack=1, fdecay=250, fsustain=10, frelease=200,
                 attack=1, decay=20000, sustain=100, release=150, level=-4)),
    dict(name="Shift Lead", category="Leads", file="leads_08_shift_lead", srcA=None, srcB=None, b_off=True,
         fx=dict(polyMode="MONO", legato=True, glide=100, warp_type="SHIFT", warp_sync=False, warp_rate=0.5, warp_amount=15, warp_mix=35,
                 dly_mix=35, dly_div="1/8.", rev_mix=40, rev_size=65, cho_mix=10, drift_pitch=8, drift_cutoff=20),
         a=src("Soft Lead", level=-4)),
    dict(name="Square Lead", category="Leads", file="leads_09_square_lead", srcA=("Leads", "Square Pluck Lead"), srcB=None, b_off=True,
         macros={"mood": {"a_padMorph": 0.0, "b_padMorph": 0.0, "a_cutoff": [0.3, 1.1]}},
         fx=dict(polyMode="MONO", legato=False, glide=40, dly_mix=35, dly_div="1/8.", dly_feedback=40, tape_drive=35, rev_mix=25, width=90),
         a=layer(engine="PAD", octave=1, padMorph=95, padUnison=0, cutoff=1400, keytrack=30, reso=15, fenvAmt=35, fattack=1, fdecay=300, fsustain=20,
                 frelease=300, attack=1, decay=500, sustain=25, release=250, level=-4)),
    dict(name="Growl Bass", category="Bass", file="bass_05_growl_bass", srcA=("Bass", "Growl Formant"), srcB=None,
         fx=dict(polyMode="MONO", legato=True, glide=40, tape_drive=75, tape_tone=15, rev_on=False, rev_mix=0, cho_mix=0, dly_mix=0, width=0),
         a=layer(engine="FORMANT", octave=-1, voxVowel=30, voxFormant=20, voxMove=30, cutoff=1200, keytrack=20, reso=5, fenvAmt=0,
                 attack=3, decay=20000, sustain=100, release=150, level=-4),
         b=src("Sub", level=-6)),
    dict(name="Rubber Bass", category="Bass", file="bass_06_rubber_bass", srcA=("Bass", "Rubber Saw"), srcB=None, b_off=True,
         fx=dict(polyMode="MONO", legato=True, glide=30, tape_drive=40, tape_tone=15, rev_on=False, rev_mix=0, cho_mix=0, dly_mix=0, width=0),
         a=layer(engine="PAD", octave=-1, padMorph=45, padUnison=0, cutoff=350, keytrack=30, reso=65, fenvAmt=85, fattack=1, fdecay=120, fsustain=10,
                 frelease=150, attack=1, decay=400, sustain=45, release=120, level=0)),
    dict(name="Wobble Bass", category="Bass", file="bass_07_wobble_bass", srcA=("Bass", "Wobble Square"), srcB=None,
         macros={"mood": {"a_padMorph": 0.0, "b_padMorph": 0.0}},
         fx=dict(polyMode="MONO", legato=True, glide=40, lfo1_shape="SINE", lfo1_sync=True, lfo1_div="1/8", lfo1_depth=60, tape_drive=70, tape_tone=15,
                 rev_on=False, rev_mix=0, cho_mix=0, dly_mix=0, width=30),
         a=layer(engine="PAD", octave=-1, padMorph=90, padUnison=0, cutoff=300, keytrack=0, reso=40, fenvAmt=0,
                 attack=3, decay=20000, sustain=100, release=150, level=-4),
         b=src("Sub", level=-6)),
    # --- BODY: akustische Instrumente mit Korpus (25.12.2026) ---
    dict(name="Midnight Nylon", category="Plucks", file="plucks_11_midnight_nylon", srcA=("Acoustic", "Nylon"), srcB=None, b_off=True,
         fx=dict(tape_drive=16, tape_tone=8, width=145, cho_mix=16, cho_rate=0.28, dly_mix=13, dly_div="1/8.", dly_feedback=30, dly_tone=65,
                 rev_mix=26, rev_size=58, rev_decay=2.8, rev_damp=4200, drift_pitch=1.5, drift_cutoff=4),
         a=layer(engine="BODY", bodyKind="NYLON", bodyTone=40, bodyLife=58, cutoff=11000, keytrack=20, reso=0, fenvAmt=0,
                 attack=0, decay=20000, sustain=100, release=700, level=0)),
    dict(name="Shadow Cello", category="Leads", file="leads_10_shadow_cello", macros={"mood": {"a_bodyTone": [0.4, 1.0], "b_bodyTone": [0.4, 1.0], "a_cutoff": [0.3, 1.1], "b_cutoff": [0.3, 1.1]}}, srcA=("Acoustic", "Solo Cello"), srcB=None,
         fx=dict(polyMode="MONO", legato=True, glide=75, tape_drive=14, tape_tone=10, width=135, rev_mix=34, rev_size=68, rev_decay=3.6, rev_damp=3800,
                 rev_predelay=28, drift_pitch=2, drift_cutoff=6),
         a=layer(engine="BODY", bodyKind="CELLO", bodyTone=56, bodyLife=62, cutoff=5500, keytrack=20, reso=0, fenvAmt=0,
                 attack=50, decay=20000, sustain=100, release=600, level=0, pan=-22),
         b=layer(engine="BODY", bodyKind="CELLO", bodyTone=56, bodyLife=62, cutoff=5500, keytrack=20, reso=0, fenvAmt=0,      # zweiter Spieler
                 attack=50, decay=20000, sustain=100, release=600, fattack=1, fdecay=700, fsustain=0, frelease=900, level=-4, pan=34)),
    dict(name="Smoke Reed", category="Leads", file="leads_11_smoke_reed", srcA=("Acoustic", "Dark Reed"), srcB=None, b_off=True,
         fx=dict(polyMode="MONO", legato=True, glide=55, tape_drive=18, tape_tone=10, width=125, dly_mix=16, dly_div="1/4.", dly_feedback=32, dly_tone=65,
                 rev_mix=36, rev_size=72, rev_decay=4.0, rev_damp=3600, rev_predelay=30, drift_pitch=2, drift_cutoff=5),
         a=layer(engine="BODY", bodyKind="REED", bodyTone=24, bodyLife=60, cutoff=6500, keytrack=20, reso=0, fenvAmt=0,
                 attack=14, decay=20000, sustain=100, release=260, level=0)),
    dict(name="Amber Horns", category="Pads", file="pads_17_amber_horns", srcA=("Acoustic", "Soft Horn"), srcB=None,
         fx=dict(tape_drive=20, tape_tone=14, width=150, cho_mix=22, cho_rate=0.22, rev_mix=32, rev_size=70, rev_decay=3.8, rev_damp=3400,
                 rev_predelay=25, drift_pitch=3, drift_cutoff=8),
         a=layer(engine="BODY", bodyKind="HORN", bodyTone=37, bodyLife=55, cutoff=3400, keytrack=20, reso=0, fenvAmt=0,
                 attack=55, decay=20000, sustain=100, release=650, level=-3, pan=-30),
         b=layer(engine="BODY", bodyKind="HORN", bodyTone=37, bodyLife=55, cutoff=3400, keytrack=20, reso=0, fenvAmt=0,       # zweite Gruppe
                 attack=55, decay=20000, sustain=100, release=650, fattack=1, fdecay=700, fsustain=0, frelease=900, level=-3, pan=30)),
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
        b.update(pr.get("b", {}))
        for k, v in b.items():
            params["b_" + k] = v
        doc = {"name": pr["name"], "category": pr["category"], "params": params}
        if pr.get("macros"):
            doc["macros"] = pr["macros"]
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
