"""Amplitude-dependent pitch from tension modulation.

When a membrane vibrates with large amplitude its in-plane tension rises, so the
restoring force grows with displacement. The simplest model of one mode is the
Duffing oscillator

    x'' + w0^2 x + beta x^3 = 0

whose frequency rises with amplitude. For small beta the first-order result is

    w(A) = w0 + 3 beta A^2 / (8 w0).

This script integrates the equation and measures the frequency, then compares
with that formula. It reproduces the mechanism behind the pitch glide and the
brightening of a hard drum stroke.

Run: python check_tension_modulation.py
"""
import numpy as np

W0 = 2.0 * np.pi * 100.0  # 100 Hz mode
BETA = 0.2 * W0 * W0     # strong enough that the shift is measurable
DT = 1.0 / 48000.0


def measure(amplitude, cycles=40):
    """Frequency from the first and last upward zero crossings."""
    x, v = amplitude, 0.0
    crossings = []
    prev = x
    t = 0.0
    period = 2.0 * np.pi / W0
    steps = int(cycles * period / DT)
    for _ in range(steps):
        # Semi-implicit (symplectic) Euler keeps the oscillator bounded.
        acc = -W0 * W0 * x - BETA * x * x * x
        v += acc * DT
        x += v * DT
        t += DT
        if prev <= 0.0 < x:
            # Linear interpolation of the crossing time.
            crossings.append(t - DT + DT * (-prev) / (x - prev))
        prev = x
    if len(crossings) < 3:
        return float("nan")
    # Upward crossings are one full period apart.
    mean_period = (crossings[-1] - crossings[0]) / (len(crossings) - 1)
    return 1.0 / mean_period


print("  amplitude   measured Hz   theory Hz   error %")
for a in (0.05, 0.2, 0.5):
    measured = measure(a)
    theory = (W0 + 3.0 * BETA * a * a / (8.0 * W0)) / (2.0 * np.pi)
    err = 100.0 * abs(measured - theory) / theory
    print(f"  {a:8.2f}   {measured:10.3f}   {theory:9.3f}   {err:6.2f}")

print()
print("Reading: the pitch climbs with amplitude, and the climb follows the")
print("cubic-stiffness formula closely at small amplitudes. That is tension")
print("modulation: a hard strike is not just louder, it is sharper and its")
print("pitch glides as the amplitude decays.")
