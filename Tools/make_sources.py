#!/usr/bin/env python3
"""Klänge (Quellen) für Sound A/B aus den Werkspresets ableiten.

Jeder Layer eines Werkspresets (A immer, B wenn an) wird ein Kandidat: Instrument + Regler + Filter + Hüllkurven,
ohne Effekte. Danach (siehe README):
  ./build/NightTests --source-similarity /tmp/src.txt      -> /tmp/src.csv
  python3 Tools/select_distinct.py /tmp/src.csv --drop-files Source/presets/sources
  ./build/NightTests --source-levels > /tmp/srclev.txt && python3 Tools/level_sources.py /tmp/srclev.txt
Aufruf: python3 Tools/make_sources.py [--keep]   (--keep: vorhandene Klänge nicht löschen, nur fehlende ergänzen)
"""
import json, glob, os, re, sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
FACT = os.path.join(ROOT, "Source", "presets", "factory")
OUT = os.path.join(ROOT, "Source", "presets", "sources")
FAMILY = {"BELL": "Bells", "PLUCK": "Plucks", "PAD": "Pads", "AIR": "Choirs", "KEYS": "Piano",
          "VOX": "Formant", "FORMANT": "Formant", "GRAIN": "Particles", "TINE": "E-Piano"}
SKIP = {"on", "level", "pan"}

def slug(s):
    return re.sub(r"[^a-z0-9]+", "_", s.lower()).strip("_")

# Sound B hat andere Standardwerte als Sound A (Params.cpp) - ein Klang wird als Layer A gelesen,
# darum werden sie bei B-Layern ausdrücklich eingetragen
B_DEFAULTS = {"engine": "PAD", "cutoff": 6000.0, "fenvAmt": 10.0, "attack": 600.0, "decay": 2000.0, "release": 2500.0,
              "fattack": 800.0, "fdecay": 3000.0, "fsustain": 40.0, "frelease": 2500.0}

def layer(params, L):
    pre = "a_" if L == 0 else "b_"
    d = {k[2:]: v for k, v in params.items() if k.startswith(pre) and k[2:] not in SKIP}
    if L == 1:
        for k, v in B_DEFAULTS.items():
            d.setdefault(k, v)
    d.setdefault("engine", "BELL")
    return d

def main():
    keep = "--keep" in sys.argv
    if not keep:
        for f in glob.glob(os.path.join(OUT, "*.json")):
            os.remove(f)
    have = {json.load(open(f))["name"] for f in glob.glob(os.path.join(OUT, "*.json"))}
    n = 0
    for fn in sorted(glob.glob(os.path.join(FACT, "*.json"))):
        p = json.load(open(fn))
        prm = p["params"]
        for L in (0, 1):
            if L == 1 and not prm.get("b_on"):
                continue
            d = layer(prm, L)
            name = p["name"] if L == 0 else p["name"] + " II"
            if name in have:
                continue
            fam = FAMILY[d["engine"]]
            out = os.path.join(OUT, f"{slug(fam)}_{slug(name)}.json")
            json.dump({"name": name, "family": fam, "params": d}, open(out, "w"), indent=2)
            open(out, "a").write("\n")
            n += 1
    print(n, "Klänge geschrieben")

if __name__ == "__main__":
    main()
