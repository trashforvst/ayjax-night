#!/usr/bin/env python3
"""Klangfarbe der Werkspresets an Referenz-Ausschnitte anpassen (ohne dass jemand hören muss).

Die Referenzen selbst (Audio) liegen NICHT im Projekt - nur ihre Fingerabdrücke in Tools/reference_prints.json
(Energie in 25 Bändern, Stereobreite, Lautstärke-Wackeln, Rauschanteil, Rolloff).

    python3 Tools/fit_reference.py report                 # Abstand jedes Presets zur nächsten Referenz
    python3 Tools/fit_reference.py tune [Name ...]        # Tonfarbe (Filter, Breite, Hall, Chorus, Tape, Sub) anpassen
    python3 Tools/fit_reference.py add NAME datei.wav t0 t1 "38,57,65,74"   # neue Referenz aufnehmen
Braucht: numpy, librosa (pip install librosa). Danach Pegel abgleichen und --similarity laufen lassen.
"""
import glob, json, math, os, random, subprocess, sys
import numpy as np, librosa

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
NT = os.path.join(ROOT, "build", "NightTests")
PRINTS = os.path.join(ROOT, "Tools", "reference_prints.json")
FACT = os.path.join(ROOT, "Source", "presets", "factory")
BANDS = np.geomspace(40, 16000, 26)

def load(path, t0, t1, sr=44100):
    y, _ = librosa.load(path, sr=sr, mono=False, offset=t0, duration=t1 - t0)
    return y

def feats(y, sr=44100):
    m = y.mean(0); s = (y[0] - y[1]) / 2
    S = np.abs(librosa.stft(m, n_fft=8192, hop_length=2048)) ** 2; f = librosa.fft_frequencies(sr=sr, n_fft=8192); P = S.mean(1)
    E = np.array([P[(f >= a) & (f < b)].sum() for a, b in zip(BANDS[:-1], BANDS[1:])]) + 1e-20
    E = np.maximum(10 * np.log10(E / E.max()), -70)
    env = librosa.feature.rms(y=m, frame_length=1024, hop_length=256)[0]; d = 20 * np.log10(env + 1e-9); d = d - np.convolve(d, np.ones(40) / 40, "same")
    return dict(E=E.tolist(), flat=float(librosa.feature.spectral_flatness(S=S).mean()),
                width=float(10 * np.log10((np.sum(s ** 2) + 1e-14) / (np.sum(m ** 2) + 1e-14))),
                am=float(np.std(d[40:-40])) if len(d) > 100 else 0.0, roll=float(librosa.feature.spectral_rolloff(S=S, sr=sr, roll_percent=0.9).mean()))

def dist(a, b):
    A, B = np.array(a["E"]), np.array(b["E"]); w = np.where((A > -60) | (B > -60), 1.0, 0.2)
    spec = np.sqrt(np.sum(w * (A - B) ** 2) / np.sum(w))
    return float(np.sqrt(spec ** 2 + 0.3 * (a["width"] - b["width"]) ** 2 + (2 * (a["am"] - b["am"])) ** 2
                         + 0.2 * (10 * np.log10((a["flat"] + 1e-6) / (b["flat"] + 1e-6))) ** 2))

def render(params, notes, tag="fit"):
    fn = f"/tmp/ayx_{tag}.json"; json.dump({"name": "fit", "category": "Pads", "params": params}, open(fn, "w"))
    subprocess.run([NT, "--render-json", fn, "--notes", notes, "--hold", "2.2", "--seconds", "2.5", "--out", f"/tmp/ayx_{tag}.wav"], check=True, capture_output=True)
    return feats(load(f"/tmp/ayx_{tag}.wav", 0.3, 1.9))

SPACE = {"a_cutoff": (200, 4000, "log"), "a_keytrack": (0, 100, "lin"), "a_reso": (0, 35, "lin"), "width": (10, 120, "lin"), "cho_mix": (0, 40, "lin"),
         "rev_mix": (5, 40, "lin"), "rev_size": (15, 80, "lin"), "tape_tone": (0, 90, "lin"), "tape_drive": (0, 45, "lin"), "drift_pitch": (0, 10, "lin")}
SPACE_B = {"blend": (0, 60, "lin"), "b_cutoff": (80, 1500, "log")}

def main():
    refs = json.load(open(PRINTS))
    cmd = sys.argv[1] if len(sys.argv) > 1 else "report"
    if cmd == "add":
        name, path, t0, t1, notes = sys.argv[2:7]
        refs[name] = {"notes": notes, "source": os.path.basename(path), "print": feats(load(path, float(t0), float(t1)))}
        json.dump(refs, open(PRINTS, "w"), indent=1); print("Referenz", name, "gespeichert"); return
    only = set(sys.argv[2:])
    for fn in sorted(glob.glob(os.path.join(FACT, "*.json"))):
        doc = json.load(open(fn)); p = doc["params"]
        if (only and doc["name"] not in only) or p.get("polyMode") == "MONO":
            continue
        scores = {k: dist(render(p, r["notes"]), r["print"]) for k, r in refs.items()}
        target = min(scores, key=scores.get)
        if cmd == "report":
            print(f"{doc['name']:18s} nächste Referenz {target}: {scores[target]:.1f}"); continue
        space = dict(SPACE); space.update(SPACE_B if p.get("b_on") else {})
        rng = random.Random(3); cur = dict(p); best = scores[target]; start = best
        for k, (lo, hi, sc) in space.items():
            cur.setdefault(k, (lo + hi) / 2)
        for i in range(220):
            q = dict(cur); s = 0.2 if i < 110 else 0.07
            for k, (lo, hi, sc) in space.items():
                if rng.random() < 0.35:
                    v = float(q[k])
                    q[k] = min(hi, max(lo, math.exp(math.log(max(v, lo)) + rng.gauss(0, s * math.log(hi / lo))) if sc == "log" else v + rng.gauss(0, s * (hi - lo))))
            d = dist(render(q, refs[target]["notes"]), refs[target]["print"])
            if d < best:
                best, cur = d, q
        for k in space:
            cur[k] = round(float(cur[k]), 1)
        doc["params"] = cur; json.dump(doc, open(fn, "w"), indent=2); open(fn, "a").write("\n")
        print(f"{doc['name']:18s} -> {target}: {start:.1f} -> {best:.1f}")

if __name__ == "__main__":
    main()
