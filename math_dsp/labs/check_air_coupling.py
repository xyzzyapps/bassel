"""Two heads sharing one enclosed air spring.

Reproduces the mechanism reported for air-coupled membranes: the cavity
compliance couples the two heads, so a degenerate pair splits into a symmetric
mode whose frequency rises and an antisymmetric mode that does not move.

    x1'' + w1^2 x1 = -kappa (x1 + x2)
    x2'' + w2^2 x2 = -kappa (x1 + x2)

Run: python check_air_coupling.py
"""
import numpy as np


def modes(w1, w2, kappa):
    """Frequencies of the coupled pair (square roots of the eigenvalues)."""
    k = np.array([[w1 * w1 + kappa, kappa], [kappa, w2 * w2 + kappa]])
    return np.sort(np.sqrt(np.linalg.eigvalsh(k)))


print("Two identical heads, one cavity compliance kappa")
print("  kappa   modes (Hz)        split")
for kappa in (0.0, 0.05, 0.2, 0.5):
    m = modes(1.0, 1.0, kappa)
    print(f"  {kappa:5.2f}   {m[0]:.4f} {m[1]:.4f}   {m[1] - m[0]:.4f}")

print()
print("Unequal heads keep the lower mode close to the softer head")
for kappa in (0.0, 0.2):
    m = modes(1.0, 1.3, kappa)
    print(f"  kappa={kappa:4.2f}  {m[0]:.4f} {m[1]:.4f}")

print()
print("Reading: at kappa = 0 the pair is degenerate. Turning the cavity on")
print("leaves the antisymmetric mode at its old pitch (the two heads move")
print("opposite ways, so the air volume does not change) and pushes the")
print("symmetric one up. That is the mode splitting the papers measure, and it")
print("is why an enclosed air cavity matters for a two-headed drum.")
