"""Composite membrane of an Indian drum (Ramakrishna and Sondhi).

A circular membrane with a central patch of areal-density ratio sigma out to
radius b. Inside the patch the solution is J_n; outside it is a mixture of J_n
and Y_n. This lab matches displacement and slope at the patch edge and finds
the clamped-rim roots.

It is deliberately an independent implementation: it uses Y_n, while the C++
solver in bassel avoids Y_n entirely and integrates Bessel's equation outward.
Agreement between the two is evidence that neither has a hidden bug.

Run: python check_loaded_membrane.py
"""
import numpy as np
from scipy.optimize import brentq
from scipy.special import jv, jvp, yv, yvp


def rim(k, n, sigma, b):
    """Outer solution at the rim for wavenumber k."""
    if b <= 1e-9 or sigma <= 1.0:
        return jv(n, k)
    kin = k * np.sqrt(sigma)
    u0 = jv(n, kin * b)
    du0 = kin * jvp(n, kin * b)
    mat = np.array([[jv(n, k * b), yv(n, k * b)],
                    [k * jvp(n, k * b), k * yvp(n, k * b)]])
    a, c = np.linalg.solve(mat, [u0, du0])
    return a * jv(n, k) + c * yv(n, k)


def partials(sigma, b, nmax=4, kmax=12.0, step=0.01):
    roots = []
    for n in range(nmax):
        lo, flo = 1e-4, rim(1e-4, n, sigma, b)
        k = lo + step
        while k <= kmax:
            f = rim(k, n, sigma, b)
            if np.isfinite(f) and np.isfinite(flo) and (f < 0.0) != (flo < 0.0):
                try:
                    roots.append(brentq(lambda x: rim(x, n, sigma, b), lo, k, xtol=1e-12))
                except ValueError:
                    pass
            lo, flo = k, f
            k += step
    return np.sort(np.array(roots))


print("Partial ratios (fundamental = 1) for a central patch")
print("  sigma     b     first six ratios              mean distance from 1:2:3:4:")
for sigma, b in ((1.0, 0.0), (10.0, 0.45), (40.0, 0.40)):
    r = partials(sigma, b)
    ratios = r[:6] / r[0]
    want = np.arange(1, 7, dtype=float)
    err = np.mean(np.abs(ratios - want) / want)
    print(f"  {sigma:5.1f}  {b:4.2f}   " + " ".join(f"{x:6.3f}" for x in ratios) + f"   {err:6.3f}")

print()
print("Reading: the unloaded head is inharmonic (1, 1.59, 2.14, ...). With a")
print("heavy central patch the low ratios collapse towards 1:2:3..., which is")
print("the property that gives the tabla its pitch. The same trend, computed a")
print("different way, is what bassel's stepped-density solver produces.")
