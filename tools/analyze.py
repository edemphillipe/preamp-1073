#!/usr/bin/env python3
"""Measures the Ruby 73 DSP and compares it with the published 1073 specs.

Usage: python3 tools/analyze.py <path to measure binary> <output dir>
Build the binary with: c++ -std=c++17 -O2 -I Source tools/measure.cpp -o measure
"""
import subprocess, sys, os
import numpy as np
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt

MEASURE, OUT = sys.argv[1], sys.argv[2]
FS = 192000.0
os.makedirs(OUT, exist_ok=True)

def ir(**kw):
    args = [MEASURE, "ir"] + [f"{k}={v}" for k, v in kw.items()]
    h = np.loadtxt(subprocess.run(args, capture_output=True, text=True, check=True).stdout.splitlines())
    H = np.fft.rfft(h)
    f = np.fft.rfftfreq(len(h), 1 / FS)
    return f, 20 * np.log10(np.abs(H) + 1e-12)

def thd(freq, level, **kw):
    args = [MEASURE, "thd", str(freq), str(level)] + [f"{k}={v}" for k, v in kw.items()]
    v = [float(x) for x in subprocess.run(args, capture_output=True, text=True, check=True).stdout.split()]
    return {"thd": v[0], "h": v[1:7], "gain": v[7]}

def style(ax, title, ylim=(-20, 20)):
    ax.set_xscale("log"); ax.set_xlim(10, 40000); ax.set_ylim(*ylim)
    ax.set_xticks([20, 50, 100, 200, 500, 1000, 2000, 5000, 10000, 20000])
    ax.set_xticklabels(["20", "50", "100", "200", "500", "1k", "2k", "5k", "10k", "20k"])
    ax.grid(True, which="both", alpha=0.3); ax.set_title(title); ax.set_xlabel("Hz"); ax.set_ylabel("dB")

base = dict(gain=2)  # LINE 0 = unity, clean reference
f, flat = ir(**base)
summary = []

# 1. flat response
fig, ax = plt.subplots(figsize=(8, 4))
ax.axhspan(-0.5, 0.5, color="green", alpha=0.12, label="Especificação 1073: ±0,5 dB (20 Hz–20 kHz)")
ax.plot(f, flat, label="Ruby 73 (EQ em 0)")
style(ax, "Resposta com EQ zerado", (-3, 2)); ax.legend(loc="lower left"); fig.tight_layout()
fig.savefig(f"{OUT}/1-resposta-plana.png", dpi=110); plt.close(fig)
band = (f >= 20) & (f <= 20000)
summary.append(f"Resposta 20 Hz–20 kHz com EQ em 0: {flat[band].min():+.2f} a {flat[band].max():+.2f} dB (especificação: ±0,5 dB)")

# 2. HPF
fig, ax = plt.subplots(figsize=(8, 4))
for hz in (50, 80, 160, 300):
    f, r = ir(hpf=hz, **base); ax.plot(f, r - flat, label=f"{hz} Hz")
    m3 = f[np.argmin(np.abs((r - flat)[(f > 10) & (f < 1000)] + 3)) + np.argmax(f > 10)]
    lo, hi = np.interp([hz / 2, hz / 4], f, r - flat)
    summary.append(f"HPF {hz} Hz: -3 dB em {m3:.0f} Hz, inclinação {lo - hi:.1f} dB/oitava (especificação: 18 dB/oitava)")
ax.axhline(-3, color="k", lw=0.6, ls="--")
style(ax, "Filtro passa-altas (18 dB/oitava)", (-40, 3)); ax.legend(); fig.tight_layout()
fig.savefig(f"{OUT}/2-hpf.png", dpi=110); plt.close(fig)

# 3. low shelf
fig, ax = plt.subplots(figsize=(8, 4))
for i, hz in enumerate((35, 60, 110, 220)):
    for db in (16, -16):
        f, r = ir(low=hz, lowdb=db, **base)
        ax.plot(f, r - flat, color=f"C{i}", label=f"{hz} Hz" if db > 0 else None)
    if hz == 110:
        f, r = ir(low=hz, lowdb=16, **base); d = r - flat
        sel = (f > 150) & (f < 2000)
        summary.append(f"LOW 110 Hz +16: máximo {d[f < 150].max():+.1f} dB, vale acima do shelf {d[sel].min():+.1f} dB (a curva do 1073 tem esse 'calombo' + pequena queda)")
style(ax, "LOW shelf (35/60/110/220 Hz, ±16 dB)"); ax.legend(); fig.tight_layout()
fig.savefig(f"{OUT}/3-low.png", dpi=110); plt.close(fig)

# 4. mid
fig, ax = plt.subplots(figsize=(8, 4))
for i, hz in enumerate((360, 700, 1600, 3200, 4800, 7200)):
    for db in (18, -18):
        f, r = ir(mid=hz, middb=db, **base); d = r - flat
        ax.plot(f, d, color=f"C{i}", label=f"{hz/1000:g} kHz" if db > 0 else None)
        if db > 0:
            pk = f[np.argmax(d)]
            summary.append(f"MID {hz/1000:g} kHz +18: pico de {d.max():+.1f} dB em {pk:.0f} Hz")
style(ax, "MID (0,36–7,2 kHz, ±18 dB)"); ax.legend(ncol=3); fig.tight_layout()
fig.savefig(f"{OUT}/4-mid.png", dpi=110); plt.close(fig)

# 5. high shelf
fig, ax = plt.subplots(figsize=(8, 4))
for db in (16, 8, 4, -4, -8, -16):
    f, r = ir(highdb=db, **base); ax.plot(f, r - flat, label=f"{db:+d} dB")
f, r = ir(highdb=16, **base)
summary.append(f"HIGH 12 kHz +16: {np.interp(12000, f, r - flat):+.1f} dB em 12 kHz, {np.interp(20000, f, r - flat):+.1f} dB em 20 kHz")
style(ax, "HIGH shelf 12 kHz (±16 dB)"); ax.legend(ncol=2); fig.tight_layout()
fig.savefig(f"{OUT}/5-high.png", dpi=110); plt.close(fig)

# 6. THD vs level
levels = np.arange(-24, 15, 2)
fig, ax = plt.subplots(figsize=(8, 4.2))
for freq, lab in ((1000, "1 kHz"), (40, "40 Hz")):
    vals = [thd(freq, l, **base)["thd"] for l in levels]
    ax.plot(levels, vals, marker="o", ms=3, label=f"Ruby 73, {lab} (LINE 0)")
vals = [thd(1000, l, gain=13)["thd"] for l in levels]
ax.plot(levels, vals, marker="o", ms=3, ls="--", label="Ruby 73, 1 kHz (MIC 50)")
ax.scatter([2], [0.07], color="red", zorder=5, label="Especificação 1073: < 0,07% a +20 dBu")
ax.axvline(8, color="gray", ls=":", label="Saída máxima 1073: +26 dBu")
ax.set_yscale("log"); ax.set_ylim(0.001, 50); ax.grid(True, which="both", alpha=0.3)
ax.set_xlabel("Nível de saída (dBFS; 0 dBFS = +18 dBu)"); ax.set_ylabel("THD (%)")
ax.set_title("Distorção x nível"); ax.legend(fontsize=8); fig.tight_layout()
fig.savefig(f"{OUT}/6-thd.png", dpi=110); plt.close(fig)
for freq, l in ((1000, -18), (1000, 2), (1000, 8), (40, 2)):
    r = thd(freq, l, **base)
    summary.append(f"THD {freq} Hz a {l:+d} dBFS ({l+18:+d} dBu): {r['thd']:.3f}% (2ª harm. {r['h'][0]:.0f} dB, 3ª {r['h'][1]:.0f} dB)")

# 7. harmonic profile when pushed
fig, ax = plt.subplots(figsize=(8, 3.6))
for j, l in enumerate((2, 6, 8)):
    r = thd(1000, l, **base)
    ax.bar(np.arange(2, 8) + (j - 1) * 0.25, r["h"], width=0.25, bottom=0, label=f"{l:+d} dBFS ({l+18:+d} dBu)")
ax.set_xticks(range(2, 8)); ax.set_xticklabels([f"{k}ª" for k in range(2, 8)])
ax.set_ylim(-120, 0); ax.set_ylabel("dB abaixo da fundamental"); ax.grid(True, axis="y", alpha=0.3)
ax.set_title("Harmônicos a 1 kHz"); ax.legend(); fig.tight_layout()
fig.savefig(f"{OUT}/7-harmonicos.png", dpi=110); plt.close(fig)

# 8. gain steps
labels = ["L-10", "L-5", "L0", "L+5", "L+10", "L+15", "L+20"] + [f"M{v}" for v in range(20, 85, 5)]
expected = [-10, -5, 0, 5, 10, 15, 20] + [v - 50 for v in range(20, 85, 5)]
got = [thd(1000, -60, gain=i)["gain"] for i in range(20)]
err = max(abs(a - b) for a, b in zip(got, expected))
summary.append(f"Degraus de ganho: 20 posições de 5 dB, erro máximo {err:.2f} dB (MIC calibrado para MIC 50 = ganho unitário)")
fig, ax = plt.subplots(figsize=(8, 3.6))
ax.plot(range(20), expected, "o", label="Esperado (5 dB por degrau)")
ax.plot(range(20), got, "x", label="Medido")
ax.set_xticks(range(20)); ax.set_xticklabels(labels, rotation=60, fontsize=7)
ax.set_ylabel("Ganho (dB)"); ax.grid(True, alpha=0.3); ax.legend(); ax.set_title("Chave de ganho")
fig.tight_layout(); fig.savefig(f"{OUT}/8-ganho.png", dpi=110); plt.close(fig)

print("\n".join(summary))
