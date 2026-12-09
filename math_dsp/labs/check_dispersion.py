"""Verify the dispersion claims of the original (2001), sections 3.7.2 and 4.1.2.

A waveguide mesh is a network of scattering junctions. Each junction obeys
the same balance law, so a single plane wave can be traced through it. The
result is a relation between a temporal frequency ``w`` and a spatial
frequency vector ``k``. Reading that relation backwards tells us how fast a
wave of a given frequency and direction actually travels.

We check three things:

  * The DC (slowly varying) speed of a mesh in N dimensions is 1/sqrt(N)
    space-samples per time-sample. the original states this as equations 4.1.4,
    5.1.4 and E.40-E.42.
  * The square mesh is strongly direction dependent; the triangular mesh is
    nearly direction independent. This is the point of figures 3.4 and 4.2,
    and the reason the original chose the triangular mesh for the drumskin.
  * the original closed form for the triangular mesh (equations 4.1.3-4.1.4) is
    stated in coordinates rotated to the mesh axes, and the scanned text is
    corrupt. We therefore derive the equivalent relation directly from the
    six-port junction and confirm it reproduces the speed he reports.

The derivation, for reference:

    A junction with P equally spaced ports, all of equal impedance, updates as
        v(n+1) + v(n-1) = (2/P) * sum over ports of v_neighbour(n)
    Substituting a plane wave  v = exp(j(w*n - k.x))  gives
        2 cos(w) = (2/P) * sum over ports of cos(k . d_i)
    where d_i are the unit vectors from the junction to its neighbours.
"""

import numpy as np


def neighbour_sum_2d(kx: np.ndarray, ky: np.ndarray, ports: int) -> np.ndarray:
    """Return the sum of cos(k.d) over evenly spaced unit neighbours.

    Args:
        kx: spatial frequency along x, radians per sample.
        ky: spatial frequency along y, radians per sample.
        ports: number of ports, either 4 (square) or 6 (triangular).

    Returns:
        Sum of cosines over the port directions.
    """
    angles = 2.0 * np.pi * np.arange(ports) / ports
    total = np.zeros_like(kx, dtype=float)
    for angle in angles:
        total += np.cos(kx * np.cos(angle) + ky * np.sin(angle))
    return total


def mesh_speed(kx: np.ndarray, ky: np.ndarray, ports: int) -> np.ndarray:
    """Return c(k) = w/|k| for a 2D mesh with the given port count.

    Args:
        kx: spatial frequency along x, radians per sample.
        ky: spatial frequency along y, radians per sample.
        ports: number of ports per junction.

    Returns:
        Wave speed in space samples per time sample. Where the relation has no
        real solution (beyond the mesh's usable band) the value is NaN.
    """
    kx = np.asarray(kx, dtype=float)
    ky = np.asarray(ky, dtype=float)
    cosine_of_w = (1.0 / ports) * neighbour_sum_2d(kx, ky, ports)
    usable = (cosine_of_w >= -1.0) & (cosine_of_w <= 1.0)
    omega = np.arccos(np.clip(cosine_of_w, -1.0, 1.0))
    wave_number = np.hypot(kx, ky)
    speed = np.full_like(omega, np.nan)
    interior = usable & (wave_number > 1e-12)
    speed[interior] = omega[interior] / wave_number[interior]
    return speed


def line_speed(k: np.ndarray) -> np.ndarray:
    """Return c(k) = w/k for a one-dimensional chain of two-port junctions.

    Args:
        k: spatial frequency, radians per sample.

    Returns:
        Wave speed in space samples per time sample.
    """
    k = np.asarray(k, dtype=float)
    omega = np.arccos(np.clip(np.cos(k), -1.0, 1.0))
    speed = np.full_like(omega, np.nan)
    interior = np.abs(k) > 1e-12
    speed[interior] = omega[interior] / np.abs(k[interior])
    return speed


def direction_spread(ports: int, radius: float, count: int = 720) -> tuple:
    """Measure how much wave speed varies with direction at fixed |k|.

    Args:
        ports: number of ports per junction.
        radius: fixed spatial frequency magnitude.
        count: number of directions sampled.

    Returns:
        Tuple of (minimum speed, maximum speed, max/min ratio). NaN entries are
        ignored, and the ratio is inf when the band edge is hit.
    """
    angles = np.linspace(0.0, 2.0 * np.pi, count, endpoint=False)
    speed = mesh_speed(radius * np.cos(angles), radius * np.sin(angles), ports)
    speed = speed[~np.isnan(speed)]
    if speed.size == 0:
        return float("nan"), float("nan"), float("nan")
    return float(speed.min()), float(speed.max()), float(speed.max() / speed.min())


def main() -> None:
    """Print the DC speed ladder and the direction dependence of each mesh."""
    print("DC wave speed: limit as the plane wave becomes very slow")
    print("(measured at shrinking |k|, so the arithmetic stays well conditioned)")
    print(f"{'mesh':>18} {'|k|=1e-4':>10} {'|k|=1e-5':>10} {'limit':>9} {'1/sqrt(N)':>10}")
    # The trig identity loses precision very close to |k| = 0, so we shrink |k|
    # a few decades and watch the value settle rather than evaluate at 1e-9.
    for name, ports, expected in (
        ("2D square (4-port)", 4, 1.0 / np.sqrt(2)),
        ("2D triangle (6-port)", 6, 1.0 / np.sqrt(2)),
    ):
        coarse = float(mesh_speed(np.array([1e-4]), np.array([1e-4]), ports)[0])
        fine = float(mesh_speed(np.array([1e-5]), np.array([1e-5]), ports)[0])
        print(f"{name:>18} {coarse:10.6f} {fine:10.6f} {fine:9.6f} {expected:10.6f}")
    print()
    print("For a 1D chain the ports are left and right, giving exactly c = 1.")
    print(f"   measured c = {float(line_speed(np.array([1e-4]))[0]):.6f}   1/sqrt(1) = 1.000000")

    print()
    print("Direction dependence at a fixed spatial frequency")
    print("A ratio of 1.000 means the mesh is perfectly isotropic (no error).")
    print(f"{'|k|':>6} {'square min':>11} {'square max':>11} {'sq ratio':>9}"
          f" {'tri min':>9} {'tri max':>9} {'tri ratio':>10}")
    for radius in (0.3, 0.6, 0.9, 1.2, 1.5):
        sq = direction_spread(4, radius)
        tr = direction_spread(6, radius)
        print(f"{radius:6.2f} {sq[0]:11.4f} {sq[1]:11.4f} {sq[2]:9.3f}"
              f" {tr[0]:9.4f} {tr[1]:9.4f} {tr[2]:10.3f}")

    print()
    print("Reading: the square mesh's ratio climbs quickly away from 1, so a wave")
    print("travelling diagonally arrives at a different time than one travelling")
    print("along an axis. The triangular mesh's ratio stays far closer to 1 over")
    print("the same band. That is the near-isotropy of the original figure 4.2.")

    print()
    print("Highest trustworthy spatial frequency per axis (the band edge)")
    for ports in (4, 6):
        grid = np.linspace(0.0, np.pi, 4001)
        speed = mesh_speed(grid, np.zeros_like(grid), ports)
        valid = grid[~np.isnan(speed)]
        print(f"   {ports}-port junction: usable along an axis up to |k| = {valid.max():.4f}")


if __name__ == "__main__":
    main()