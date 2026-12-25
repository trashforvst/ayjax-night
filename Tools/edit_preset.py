#!/usr/bin/env python3
"""Ein Werkspreset ändern und den passenden Klang (Sound A/B) gleich mitziehen.

    python3 Tools/edit_preset.py "Warm Tines" a_cutoff=800 tape_tone=45 a_reso=15

Werte: Zahl, true/false oder Text (Auswahl-Namen wie MONO, SINE). Ändert sich ein Layer-Regler (a_/b_),
wird der Klang gesucht, der genau dem alten Layer entspricht, und mit dem neuen Layer überschrieben -
so bleibt die Regel "jeder Sound jedes Presets steht in der Klang-Liste" erfüllt.
"""
import glob, json, os, re, sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
FACT = os.path.join(ROOT, "Source", "presets", "factory")
SRC = os.path.join(ROOT, "Source", "presets", "sources")
SKIP = {"on", "level", "pan"}
ENGINES = ["BELL", "PLUCK", "PAD", "AIR", "KEYS", "FORMANT", "GRAIN", "TINE", "BODY"]

def layer_defaults():
    s = open(os.path.join(ROOT, "Source", "Params.cpp")).read()
    rows = re.findall(r'\{ "(\w+)", "[^"]*", "[^"]*", K::(\w+), (-?[\d.]+)f, (-?[\d.]+)f, (-?[\d.]+)f, (-?[\d.]+)f', s)
    return {r[0]: (float(r[4]), float(r[5])) for r in rows}

DEF = layer_defaults()

def norm(k, v):
    if k == "engine":
        if isinstance(v, str):
            v = "FORMANT" if v == "VOX" else v
            return float(ENGINES.index(v))
        return float(v)
    if isinstance(v, bool):
        return 1.0 if v else 0.0
    return float(v)

def full_layer(params, L):
    pre = "a_" if L == 0 else "b_"
    out = {}
    for k, (da, db) in DEF.items():
        if k in SKIP:
            continue
        out[k] = norm(k, params.get(pre + k, da if L == 0 else db))
    return out

def source_layer(sp):
    return {k: norm(k, sp.get(k, da)) for k, (da, db) in DEF.items() if k not in SKIP}

def same(a, b):
    return all(abs(a[k] - b[k]) <= 1e-3 * max(1.0, abs(a[k])) for k in a)

def parse_val(v):
    if v in ("true", "false"):
        return v == "true"
    try:
        f = float(v)
        return int(f) if f.is_integer() and "." not in v else f
    except ValueError:
        return v

def main():
    name = sys.argv[1]
    changes = dict(a.split("=", 1) for a in sys.argv[2:])
    fn = next(f for f in glob.glob(os.path.join(FACT, "*.json")) if json.load(open(f))["name"] == name)
    doc = json.load(open(fn))
    p = doc["params"]
    old = {L: full_layer(p, L) for L in (0, 1)}
    for k, v in changes.items():
        p[k] = parse_val(v)
    json.dump(doc, open(fn, "w"), indent=2)
    open(fn, "a").write("\n")
    for L in (0, 1):
        if L == 1 and not p.get("b_on"):
            continue
        new = full_layer(p, L)
        if same(old[L], new):
            continue
        hit = None
        for sf in glob.glob(os.path.join(SRC, "*.json")):
            sd = json.load(open(sf))
            if same(source_layer(sd["params"]), old[L]):
                hit = (sf, sd)
                break
        if hit is None:
            print(f"  Layer {'AB'[L]}: kein passender Klang gefunden - bitte von Hand anlegen")
            continue
        sf, sd = hit
        pre = "a_" if L == 0 else "b_"
        lp = {k[2:]: v for k, v in p.items() if k.startswith(pre) and k[2:] not in SKIP}
        # alle Werte, die vom Standard (Layer A) abweichen, ausdrücklich eintragen
        for k, (da, db) in DEF.items():
            if k in SKIP:
                continue
            val = new[k]
            if abs(val - da) > 1e-6 or k in lp:
                lp[k] = ENGINES[int(val)] if k == "engine" else (lp.get(k, val))
        lp = {k: lp[k] for k in lp if k in DEF}
        lp["level"] = sd["params"].get("level", 0.0)
        sd["params"] = lp
        json.dump(sd, open(sf, "w"), indent=2)
        open(sf, "a").write("\n")
        print(f"  Layer {'AB'[L]}: Klang '{sd['name']}' mitgezogen")
    print("geaendert:", name)

if __name__ == "__main__":
    main()
