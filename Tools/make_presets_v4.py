#!/usr/bin/env python3
"""Werkspresets v4: wenige, dafür warm, dunkel und fokussiert (Ambient Trap wie in den Referenzen).

Die Grundwerte stammen aus einer Anpassung an Referenz-Ausschnitte (Tools/fit_reference.py):
sehr tiefer Tiefpass mit Key-Track, schmale Stereobreite, wenig Hall, kein Rauschen, leichtes Leiern,
oft eine Sub-Oktave (Sound B = Sinus eine Oktave tiefer).

    python3 Tools/make_presets_v4.py     # ersetzt ALLE Werkspresets (Ausgangswerte)
    python3 Tools/fit_reference.py tune  # Klangfarbe an die Referenzen anpassen (schreibt in die JSON-Dateien)
Die endgültigen Werte stehen in Source/presets/factory/*.json.
"""
import glob, json, os, re

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Source", "presets", "factory")

BASE = {
    "tape_on": True, "tape_noise": 0, "tape_crush": 0, "drift_pan": 0, "drift_cutoff": 5, "drift_rate": 0.25,
    "dly_mix": 0, "shim_mix": 0, "rvs_mix": 0, "warp_type": "OFF", "atmos_type": "OFF", "cho_rate": 0.3, "cho_depth": 40,
    "rev_predelay": 15, "rev_damp": 3500, "rev_decay": 2.5,
}

def lay(L, engine, **kw):
    p = "a_" if L == 0 else "b_"
    d = {"on": True, "engine": engine, "decay": 20000, "sustain": 100, "fenvAmt": 0, "release": 1200, "reso": 5}
    d.update(kw)
    return {p + k: v for k, v in d.items()}

def sub(cutoff=300, **kw):
    """Sound B: weicher Sinus eine Oktave tiefer (Sub)."""
    return lay(1, "PAD", padMorph=0, padUnison=0, octave=-1, cutoff=cutoff, keytrack=0, attack=8, release=900, **kw)

def fx(width, rev, size, cho=0, drift=3, drive=15, tone=40, blend=None, **kw):
    d = {"width": width, "rev_mix": rev, "rev_size": size, "cho_mix": cho, "drift_pitch": drift, "tape_drive": drive, "tape_tone": tone}
    if blend is not None:
        d["blend"] = blend
    d.update(kw)
    return d

P = []
def add(cat, name, *parts):
    d = dict(BASE)
    for p in parts:
        d.update(p)
    if not d.get("b_on"):
        d["b_on"] = False
    P.append((cat, name, d))

# KEYS
add("Keys", "Muffled Grand",  lay(0, "KEYS", keysTone=30, keysWarm=75, keysDecay=6, cutoff=500, reso=20, keytrack=20, attack=10, release=700),
                              sub(220), fx(60, 12, 45, cho=25, drift=5, drive=35, tone=25, blend=25))
add("Keys", "Felt Night",     lay(0, "KEYS", keysTone=18, keysWarm=40, keysDecay=10, cutoff=1100, keytrack=55, attack=5, release=900),
                              fx(50, 24, 50, cho=0, drift=2, drive=10, tone=55))
add("Keys", "Warm Tines",     lay(0, "TINE", tineTone=85, tineBark=80, tineDecay=9, cutoff=1500, keytrack=95, attack=5, release=800),
                              fx(80, 16, 70, cho=32, drift=3, drive=5, tone=30))
# PADS
add("Pads", "Moonlit Pad",    lay(0, "PAD", padMorph=28, padUnison=15, cutoff=340, keytrack=40, attack=60, release=1500),
                              sub(220), fx(34, 18, 42, cho=10, drift=5, drive=0, tone=25, blend=18))
add("Pads", "Slow Dusk",      lay(0, "PAD", padMorph=50, padUnison=40, cutoff=700, keytrack=40, attack=1500, release=3000),
                              fx(70, 32, 60, cho=12, drift=6, drive=10, tone=45))
add("Pads", "Warm Choir",     lay(0, "AIR", airVowel=60, airBreath=20, airVibrato=20, cutoff=900, keytrack=30, attack=250, release=1800),
                              sub(380), fx(20, 25, 70, cho=20, drift=2, drive=30, tone=78, blend=14))
# PLUCKS
add("Plucks", "Dark Pluck",   lay(0, "PLUCK", pluckDamp=33, pluckPick=90, pluckDecay=3, cutoff=600, keytrack=31, attack=4, release=600),
                              fx(50, 26, 78, cho=0, drift=0, drive=18, tone=42))
add("Plucks", "Soft Bell",    lay(0, "BELL", bellBright=20, bellDecay=3, bellInharm=10, cutoff=1500, keytrack=50, attack=2, release=900, octave=1),
                              fx(50, 30, 55, cho=10, drift=2, drive=10, tone=50))
# LEADS
add("Leads", "Soft Lead",     lay(0, "PAD", padMorph=12, padUnison=0, cutoff=1400, keytrack=60, attack=15, release=400),
                              fx(30, 22, 45, cho=0, drift=4, drive=20, tone=45, polyMode="MONO", legato=True, glide=80, dly_on=True, dly_mix=18, dly_div="1/4", dly_feedback=35))

def slug(s):
    return re.sub(r"[^a-z0-9]+", "_", s.lower()).strip("_")

def main():
    old = {}
    for fn in glob.glob(os.path.join(OUT, "*.json")):
        d = json.load(open(fn))
        old[d["name"]] = d["params"]
        os.remove(fn)
    count = {}
    for cat, name, params in P:
        count[cat] = count.get(cat, 0) + 1
        if name in old:                       # Pegel behalten
            for k in ("a_level", "b_level"):
                if k in old[name]:
                    params[k] = old[name][k]
        fn = os.path.join(OUT, f"{cat.lower()}_{count[cat]:02d}_{slug(name)}.json")
        json.dump({"name": name, "category": cat, "params": params}, open(fn, "w"), indent=2)
        open(fn, "a").write("\n")
    print(len(P), "Presets geschrieben")

if __name__ == "__main__":
    main()
