#!/usr/bin/env python3
"""Hörproben prüfen ohne Ohren: Spektrogramm + Pegelverlauf pro WAV als PNG, dazu Kennzahlen.
   python3 Tools/analyze.py Hoerproben/ out_dir/"""
import sys, os, glob
import numpy as np
from scipy.io import wavfile
from scipy import signal
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt

src, dst = sys.argv[1], sys.argv[2]
os.makedirs(dst, exist_ok=True)
files = sorted(glob.glob(os.path.join(src, "*.wav")))
if len(sys.argv) > 3: files = [f for f in files if sys.argv[3] in f]
for f in files:
    sr, x = wavfile.read(f)
    x = x.astype(np.float64) / (2**31 if x.dtype == np.int32 else 2**23 if x.dtype == np.int32 else 32768.0)
    if x.ndim == 1: x = x[:, None]
    m = x.mean(axis=1)
    side = (x[:, 0] - x[:, 1]) / 2 if x.shape[1] > 1 else np.zeros_like(m)
    fr, t, S = signal.spectrogram(m, sr, nperseg=2048, noverlap=1536)
    Sdb = 10 * np.log10(S + 1e-14)
    fig, ax = plt.subplots(2, 1, figsize=(11, 6), gridspec_kw={"height_ratios": [3, 1]})
    ax[0].pcolormesh(t, fr, Sdb, vmin=Sdb.max() - 90, vmax=Sdb.max(), shading="auto", cmap="magma")
    ax[0].set_yscale("symlog", linthresh=200); ax[0].set_ylim(20, sr / 2); ax[0].set_ylabel("Hz")
    ax[0].set_title(os.path.basename(f))
    win = int(0.05 * sr)
    env = np.sqrt(np.convolve(m**2, np.ones(win) / win, mode="same"))
    ax[1].plot(np.arange(len(m)) / sr, 20 * np.log10(env + 1e-9), lw=0.6)
    ax[1].set_ylim(-80, 0); ax[1].set_ylabel("dBFS")
    plt.tight_layout(); plt.savefig(os.path.join(dst, os.path.basename(f)[:-4] + ".png"), dpi=70); plt.close()
    # Kennzahlen: Spitze, RMS, Schwerpunkt, Seite/Mitte
    spec = np.abs(np.fft.rfft(m * np.hanning(len(m))))
    freqs = np.fft.rfftfreq(len(m), 1 / sr)
    cent = (spec * freqs).sum() / spec.sum()
    bands = [(20, 60), (60, 250), (250, 1000), (1000, 4000), (4000, 12000), (12000, 20000)]
    p = spec**2
    tot = p.sum()
    b = " ".join(f"{10*np.log10(p[(freqs>=lo)&(freqs<hi)].sum()/tot+1e-12):6.1f}" for lo, hi in bands)
    print(f"{os.path.basename(f):38s} peak {20*np.log10(np.abs(x).max()+1e-12):6.1f}  rms {20*np.log10(np.sqrt((m**2).mean())+1e-12):6.1f}  "
          f"centroid {cent:6.0f} Hz  side/mid {20*np.log10(np.sqrt((side**2).mean())/np.sqrt((m**2).mean()+1e-12)+1e-12):6.1f} dB  bands[sub,bass,lowmid,mid,high,air] {b}")
