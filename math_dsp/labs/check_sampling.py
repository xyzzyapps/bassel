"""Show what sampling does to a tone, and when a fast tone impersonates a slow one.

the original (2001) section 3.2 says a waveguide result is exact "provided the
travelling wave shapes are initially bandlimited to less than half the sampling
frequency". That sentence is doing a lot of work, so this script makes it
concrete:

  * A tone can be represented exactly only if it completes fewer than half a
    cycle per sample.
  * Above that limit the samples of a fast tone are indistinguishable from the
    samples of a slow tone. The slow tone is an impostor.
  * Filtering the fast tone away before sampling avoids the impostor.
"""

import numpy as np


def sample_tone(frequency: float, sample_rate: float, count: int) -> np.ndarray:
    """Return ``count`` samples of a cosine at ``frequency`` hertz.

    Args:
        frequency: tone frequency in hertz.
        sample_rate: samples per second.
        count: number of samples.

    Returns:
        Array of samples.
    """
    index = np.arange(count)
    return np.cos(2.0 * np.pi * frequency * index / sample_rate)


def apparent_frequency(frequency: float, sample_rate: float) -> float:
    """Return the frequency a sampled tone appears to have.

    Folding: whatever falls outside the first half of the sample rate reflects
    back inside it, which is why a fast tone can wear the disguise of a slow one.

    Args:
        frequency: true tone frequency in hertz.
        sample_rate: samples per second.

    Returns:
        Apparent frequency in hertz, in the range 0 to sample_rate/2.
    """
    folded = frequency % sample_rate
    if folded > sample_rate / 2.0:
        folded = sample_rate - folded
    return float(folded)


def main() -> None:
    """Print a table of true against apparent frequencies, plus a match test."""
    sample_rate = 1000.0
    print(f"sample rate {sample_rate:.0f} Hz, so the detail limit is {sample_rate / 2:.0f} Hz")
    print()
    print(f"{'true Hz':>9} {'apparent Hz':>12} {'honest?':>8}")
    for frequency in (50.0, 200.0, 400.0, 499.0, 501.0, 600.0, 750.0, 900.0, 950.0):
        apparent = apparent_frequency(frequency, sample_rate)
        honest = abs(apparent - frequency) < 1e-9
        print(f"{frequency:9.1f} {apparent:12.1f} {'yes' if honest else 'NO, impostor':>8}")

    print()
    print("Proof that the impostor is indistinguishable, sample for sample:")
    count = 12
    fast = sample_tone(900.0, sample_rate, count)
    slow = sample_tone(100.0, sample_rate, count)
    print("   true 900 Hz:", " ".join(f"{value:+.4f}" for value in fast))
    print("   true 100 Hz:", " ".join(f"{value:+.4f}" for value in slow))
    print(f"   largest difference: {np.max(np.abs(fast - slow)):.2e}")
    print()
    print("Reading: 900 Hz folds to 100 Hz because 1000 - 900 = 100. The two")
    print("sampled lists are numerically identical, so no amount of later")
    print("processing can tell them apart. The only cure is to remove the fast")
    print("tone before sampling, which is what band-limiting means.")


if __name__ == "__main__":
    main()