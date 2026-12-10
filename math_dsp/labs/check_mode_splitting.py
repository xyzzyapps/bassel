"""Beating of a split degenerate mode pair.

A perfectly circular head has two patterns at each (n, m), rotated a quarter
turn from each other and exactly degenerate. An imperfection - uneven tuning, a
shell, an off-centre patch - splits them by delta. Their sum is

    2 cos(delta t / 2) cos(w t),

so the loudness beats at delta: the pulsing an imperfect drum shows.

Run: python check_mode_splitting.py
"""
import numpy as np
from scipy.signal import hilbert

W = 2.0 * np.pi * 200.0
SR = 48000.0
t = np.arange(4 * int(SR)) / SR

print("  split Hz   predicted beat Hz   measured beat Hz")
for delta_hz in (0.5, 2.0, 6.0):
    d = 2.0 * np.pi * delta_hz
    x = np.cos(W * t) + np.cos((W + d) * t)

    # The envelope is the magnitude of the analytic signal; its spectrum peaks
    # at the beat rate.
    env = np.abs(hilbert(x))
    env = env - env.mean()
    spec = np.abs(np.fft.rfft(env))
    freqs = np.fft.rfftfreq(len(env), 1.0 / SR)
    band = (freqs > 0.05) & (freqs < 20.0)
    measured = freqs[band][np.argmax(spec[band])]
    print(f"  {delta_hz:8.2f}   {delta_hz:16.3f}   {measured:16.3f}")

print()
print("Reading: the loudness pulses at exactly the split, not at the average")
print("frequency. A drum whose (n, m) pair is split therefore has a shimmer")
print("that a perfectly symmetric model cannot produce - which is why the")
print("single-frequency-per-mode assumption in bassel is a known idealisation.")
