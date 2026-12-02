#!/usr/bin/env python3
"""Wählt aus dem Abstands-Bericht (NightTests --similarity FILE -> FILE.csv) eine größte Menge von Presets,
die sich paarweise klar unterscheiden (auch gedreht). Gibt behaltene und zu löschende Presets aus.
Aufruf: Tools/select_distinct.py FILE.csv [--base 10] [--var 8] [--prefer Name,Name]"""
import csv, sys, argparse, collections
ap = argparse.ArgumentParser(); ap.add_argument('csv'); ap.add_argument('--base', type=float, default=10.0)
ap.add_argument('--var', type=float, default=8.0); ap.add_argument('--prefer', default='')
ap.add_argument('--avoid', default='', help='Namen mit diesem Text zuletzt wählen (z. B. " II")')
a = ap.parse_args()
conf = collections.defaultdict(set); names = set()
for r in csv.DictReader(open(a.csv), delimiter=';'):
    x, y = r['a'], r['b']; names |= {x, y}
    if float(r['base']) < a.base or float(r['var_ab']) < a.var or float(r['var_ba']) < a.var:
        conf[x].add(y); conf[y].add(x)
prefer = [p for p in a.prefer.split(',') if p]
keep, rest = [], set(names)
# gierig: zuerst bevorzugte, dann die mit den wenigsten Konflikten
while rest:
    cand = sorted(rest, key=lambda n: (prefer.index(n.split('/')[-1]) if n.split('/')[-1] in prefer else len(prefer), 1 if a.avoid and a.avoid in n else 0, len(conf[n] & rest), n))[0]
    keep.append(cand); rest -= {cand} | conf[cand]
drop = sorted(names - set(keep))
print(f"behalten {len(keep)}, löschen {len(drop)}")
print("BEHALTEN:"); [print("  " + k) for k in sorted(keep)]
print("LÖSCHEN:"); [print("  " + d) for d in drop]
