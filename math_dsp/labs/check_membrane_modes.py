"""Verify the circular-membrane mode table (the original 2001, Table 4.2).

The pattern frequencies of an ideal circular membrane are

    f_mn = j_mn * c / (2 * pi * r),      c = sqrt(T / mu),   mu = rho * b

where j_mn is the n-th root of the order-m drum-rim function (Bessel J_m).
This script recomputes the table from the material parameters so the course
never quotes a number it has not checked.
"""

import numpy as np
from scipy.special import jn_zeros


def membrane_wave_speed(tension: float, density: float, thickness: float) -> float:
    """Return the transverse wave speed c = sqrt(T / mu) in metres per second.

    Args:
        tension: surface tension T in newtons per metre.
        density: volume density rho in kilograms per cubic metre.
        thickness: membrane thickness b in metres.

    Returns:
        Wave speed c in metres per second.
    """
    areal_density = density * thickness
    return float(np.sqrt(tension / areal_density))


def mode_frequency(order: int, root_index: int, speed: float, radius: float) -> float:
    """Return f_mn for the (order, root_index) pattern in hertz.

    Args:
        order: number of diameter nodal lines (m).
        root_index: 1-based index of the rim-function root (n).
        speed: wave speed c in metres per second.
        radius: membrane radius r in metres.

    Returns:
        Pattern frequency in hertz.
    """
    root = jn_zeros(order, root_index)[root_index - 1]
    return float(root * speed / (2.0 * np.pi * radius))


def main() -> None:
    """Print the recomputed mode table beside the original values."""
    density = 2072.0
    thickness = 0.0003
    tension = 3500.0
    radius = 0.16

    speed = membrane_wave_speed(tension, density, thickness)
    areal_density = density * thickness
    print(f"areal density mu = {areal_density:.4f} kg/m^2")
    print(f"wave speed c     = {speed:.2f} m/s")

    original = [
        (0, 1, 179.5),
        (1, 1, 285.4),
        (2, 1, 384.1),
        (0, 2, 412.8),
        (3, 1, 475.7),
        (1, 2, 524.1),
        (4, 1, 566.5),
    ]
    print()
    print(f"{'mode':>6} {'root j_mn':>10} {'f (Hz)':>10} {'original':>8} {'error %':>9}")
    for order, root_index, published in original:
        root = jn_zeros(order, root_index)[root_index - 1]
        frequency = mode_frequency(order, root_index, speed, radius)
        error = 100.0 * (frequency - published) / published
        print(
            f"  {order}{root_index:<4} {root:10.4f} {frequency:10.2f} "
            f"{published:8.1f} {error:9.2f}"
        )
    print()
    print("First air-cavity Helmholtz check is done in check_mesh_modes.py.")


if __name__ == "__main__":
    main()