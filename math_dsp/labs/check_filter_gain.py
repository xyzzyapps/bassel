"""Verify the two first-order filters of Laird (2001), Appendix F.

Checks, in order:
  * the all-pass filter has unity magnitude for every frequency,
  * the low-pass magnitude matches the closed form  H = (1+a)/sqrt(1+2a cos w+a^2),
  * the coefficient-solving quadratic returns a stable root (|a| < 1),
  * the phase delay of the all-pass really is a fractional delay.
"""

import numpy as np


def allpass_response(coefficient: float, omega: np.ndarray) -> np.ndarray:
    """Return H(e^{jw}) = (a + z^-1) / (1 + a z^-1) for the given angles.

    Args:
        coefficient: filter coefficient a, must satisfy |a| < 1.
        omega: angular frequencies in radians per sample.

    Returns:
        Complex frequency response, same shape as ``omega``.
    """
    z_inverse = np.exp(-1j * omega)
    return (coefficient + z_inverse) / (1.0 + coefficient * z_inverse)


def lowpass_response(coefficient: float, omega: np.ndarray) -> np.ndarray:
    """Return H(e^{jw}) = (1 + a) / (1 + a z^-1).

    Args:
        coefficient: filter coefficient a, must satisfy |a| < 1.
        omega: angular frequencies in radians per sample.

    Returns:
        Complex frequency response, same shape as ``omega``.
    """
    z_inverse = np.exp(-1j * omega)
    return (1.0 + coefficient) / (1.0 + coefficient * z_inverse)


def lowpass_gain_closed_form(coefficient: float, omega: float) -> float:
    """Return |H| using the thesis closed form (equation F.35).

    Args:
        coefficient: filter coefficient a.
        omega: angular frequency in radians per sample.

    Returns:
        Magnitude of the low-pass response.
    """
    a = coefficient
    return (1.0 + a) / np.sqrt(1.0 + 2.0 * a * np.cos(omega) + a * a)


def coefficient_for_gain(gain: float, omega: float) -> float:
    """Solve equation F.42 for the stable low-pass coefficient.

    Args:
        gain: desired magnitude at ``omega``, with 0 < gain <= 1.
        omega: angular frequency in radians per sample.

    Raises:
        ValueError: if neither root of the quadratic is stable.

    Returns:
        The unique coefficient a with |a| < 1.
    """
    g_squared = gain * gain
    quadratic_a = g_squared - 1.0
    quadratic_b = 2.0 * (g_squared * np.cos(omega) - 1.0)
    quadratic_c = g_squared - 1.0
    discriminant = quadratic_b * quadratic_b - 4.0 * quadratic_a * quadratic_c
    roots = [
        (-quadratic_b + sign * np.sqrt(discriminant)) / (2.0 * quadratic_a)
        for sign in (1.0, -1.0)
    ]
    stable = [root for root in roots if abs(root) < 1.0]
    if len(stable) != 1:
        raise ValueError(f"expected exactly one stable root, got {roots}")
    return float(stable[0])


def main() -> None:
    """Run all four checks and print the evidence."""
    omega = np.linspace(1e-6, np.pi, 2001)

    print("1. all-pass magnitude (should be exactly 1 everywhere)")
    for a in (-0.7, -0.3, 0.0, 0.3, 0.7):
        magnitude = np.abs(allpass_response(a, omega))
        print(f"   a={a:+.1f}  min={magnitude.min():.12f}  max={magnitude.max():.12f}")

    print()
    print("2. low-pass magnitude: closed form vs evaluated complex response")
    worst = 0.0
    for a in (-0.9, -0.5, -0.2):
        evaluated = np.abs(lowpass_response(a, omega))
        closed = np.array([lowpass_gain_closed_form(a, w) for w in omega])
        worst = max(worst, float(np.max(np.abs(evaluated - closed))))
    print(f"   worst absolute difference over all tested a: {worst:.3e}")

    print()
    print("3. coefficient design: ask for a gain at a frequency, read it back")
    for gain in (0.99, 0.95, 0.9, 0.8):
        for frequency_hz, sample_rate in ((100.0, 22050.0), (1000.0, 22050.0)):
            w = 2.0 * np.pi * frequency_hz / sample_rate
            a = coefficient_for_gain(gain, w)
            achieved = float(np.abs(lowpass_response(a, np.array([w]))[0]))
            print(
                f"   target {gain:.2f} at {frequency_hz:6.0f} Hz -> a={a:+.6f}"
                f"  achieved {achieved:.6f}  stable={abs(a) < 1}"
            )

    print()
    print("4. all-pass phase delay really is a fractional delay")
    for a in (-0.5, 0.0, 0.5):
        delays = []
        for w in (0.05, 0.1, 0.2):
            h = allpass_response(a, np.array([w]))[0]
            delays.append(-np.angle(h) / w)
        print(f"   a={a:+.1f}  phase delay at w=0.05,0.1,0.2: "
              + "  ".join(f"{d:.4f}" for d in delays)
              + f"   theory (1-a)/(1+a)={((1 - a) / (1 + a)):.4f}")


if __name__ == "__main__":
    main()