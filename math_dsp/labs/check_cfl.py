"""Stability bound of a 1D wave scheme.

The second-order recursion for a stretched string on a grid,

    y[n+1] = 2 y[n] - y[n-1] + mu^2 (y[i+1] - 2 y[i] + y[i-1]),

is stable only while the Courant number mu = c dt/dx is at most one. This is the
numerical-stability criterion that Bilbao's treatment formalises; here it is
measured rather than proved.

Run: python check_cfl.py
"""
import numpy as np


def peak_after(mu, steps=2000, n=64):
    """Peak amplitude after `steps`, or (inf, step) once it diverges."""
    y = np.zeros(n)
    y_prev = np.zeros(n)
    y[n // 2] = 1.0
    y_prev[n // 2] = 1.0
    with np.errstate(over="ignore", invalid="ignore"):
        for step in range(steps):
            lap = np.zeros(n)
            lap[1:-1] = y[2:] - 2.0 * y[1:-1] + y[:-2]
            y_next = 2.0 * y - y_prev + mu * mu * lap
            y_prev, y = y, y_next
            peak = float(np.max(np.abs(y)))
            if not np.isfinite(peak) or peak > 1e6:
                return float("inf"), step + 1
    return peak, steps


print("Courant number and the peak left after 2000 steps")
print("   mu     peak       note")
for mu in (0.5, 0.9, 1.0, 1.05, 1.2):
    peak, steps = peak_after(mu)
    note = "diverged" if not np.isfinite(peak) else "bounded"
    shown = f"{peak:10.4f}" if np.isfinite(peak) else f"       inf"
    print(f"  {mu:4.2f}   {shown}   {note} after {steps} steps")

print()
print("Reading: below mu = 1 the peak stays at the injected level or decays.")
print("Above it the same arithmetic grows without bound - the scheme, not the")
print("string, is unstable. This is the band edge of module 11 and the stability")
print("condition any explicit coupled model (bassel's kicks included) must")
print("respect.")
