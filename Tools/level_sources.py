#!/usr/bin/env python3
"""Gleicht die Pegel der Klänge (Source/presets/sources) auf etwa -20 LUFS ab (jeder Klang allein auf Sound A).
    ./build/NightTests --source-levels > /tmp/srclev.txt
    python3 Tools/level_sources.py /tmp/srclev.txt      # neu bauen und wiederholen, bis 0 angepasst
"""
import glob, json, os, re, sys
TARGET = -20.0
DIR = os.path.join(os.path.dirname(__file__), "..", "Source", "presets", "sources")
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
    p = doc["params"]
    p["level"] = round(max(-36.0, min(6.0, p.get("level", 0.0) + TARGET - lufs)), 1)
    json.dump(doc, open(fn, "w"), indent=2)
    open(fn, "a").write("\n")
    changed += 1
print(f"{changed} Klänge angepasst")
