#!/usr/bin/env python3
"""Gleicht die Pegel der Werkspresets auf etwa -20 LUFS ab.

    ./build/NightTests --levels > /tmp/levels.txt
    python3 Tools/level_presets.py /tmp/levels.txt

Verschiebt a_level (und b_level, wenn Layer B an ist) um die Abweichung. Danach neu bauen und wiederholen,
bis alle Presets innerhalb von +/- 0.5 LU liegen.
"""
import glob, json, os, re, sys

TARGET = -20.0
DIR = os.path.join(os.path.dirname(__file__), "..", "Source", "presets", "factory")

measured = {}
for line in open(sys.argv[1]):
    m = re.match(r"(.+?)\s{2,}\S+\s+(-?[\d.]+) LUFS", line)
    if m:
        measured[m.group(1).strip()] = float(m.group(2))

changed = 0
for fn in sorted(glob.glob(os.path.join(DIR, "*.json"))):
    doc = json.load(open(fn))
    lufs = measured.get(doc["name"])
    if lufs is None or abs(lufs - TARGET) <= 0.3:
        continue
    delta = TARGET - lufs
    p = doc["params"]
    p["a_level"] = round(max(-36.0, min(6.0, p.get("a_level", 0.0) + delta)), 1)
    if p.get("b_on"):
        p["b_level"] = round(max(-36.0, min(6.0, p.get("b_level", -6.0) + delta)), 1)
    json.dump(doc, open(fn, "w"), indent=2)
    open(fn, "a").write("\n")
    changed += 1
print(f"{changed} presets adjusted")
