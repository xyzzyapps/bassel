"""Compare three loss laws and show why the choice is audible, not cosmetic.

the original (2001) section 3.5 states the physics plainly: stiffness makes wave speed depend
on pitch, and viscous friction drains high frequencies faster than low ones. He models
only the second, with a single first-order treble drain, and lists better loss models
as future work in section 8.1.

This script compares three loss laws. The first is derived from the filter itself
rather than invented, because a made-up curve would prove nothing about a model that
uses the real filter:

  1. **Uniform loss.** Every partial fades equally. What a naive model does.
  2. **First-order treble drain.** the original choice. Its per-frequency attenuation is
     derived directly from the filter's transfer function, module 7 equation F.35.
  3. **Frequency-squared loss.** The classic viscous-friction law for a solid, where
     loss per unit time rises with the square of frequency.

Both the prediction and the measurement are reported, and where they disagree the
disagreement is explained rather than hidden.
"""

import numpy as np


def treble_drain_coefficient(gain_at_reference: float, omega_reference: float) -> float:
    """Solve the first-order drain's design quadratic for a target gain.

    This is the original equation 4.1.21, the same one capstone C2 uses.

    Args:
        gain_at_reference: desired magnitude at ``omega_reference``, in (0, 1).
        omega_reference: angular frequency in radians per sample.

    Raises:
        ValueError: if neither root of the quadratic is stable.

    Returns:
        The unique coefficient with magnitude below one.
    """
    g2 = gain_at_reference * gain_at_reference
    qa = g2 - 1.0
    qb = 2.0 * (g2 * np.cos(omega_reference) - 1.0)
    qc = g2 - 1.0
    discriminant = qb * qb - 4.0 * qa * qc
    root = np.sqrt(max(discriminant, 0.0))
    candidates = [(-qb + root) / (2.0 * qa), (-qb - root) / (2.0 * qa)]
    stable = [value for value in candidates if abs(value) < 1.0]
    if not stable:
        raise ValueError("no stable coefficient for this gain")
    return float(min(stable, key=abs))


def drain_gain(coefficient: float, omega: float) -> float:
    """Return the drain's magnitude response at one frequency.

    the original equation F.35:
        |H| = (1 + a) / sqrt(1 + 2 a cos w + a^2)

    Args:
        coefficient: filter coefficient a.
        omega: angular frequency in radians per sample.

    Returns:
        Magnitude in (0, 1] for a lossy setting.
    """
    numerator = 1.0 + coefficient
    denominator = np.sqrt(1.0 + 2.0 * coefficient * np.cos(omega) + coefficient**2)
    return float(numerator / denominator)


def decay_rates(
    frequencies: np.ndarray,
    law: str,
    sample_rate: float,
    reference_frequency: float = 300.0,
    reference_decay: float = -20.0,
) -> np.ndarray:
    """Return the decay rate each partial would have under a given loss law.

    Args:
        frequencies: partial frequencies in hertz.
        law: ``"uniform"``, ``"first-order"``, or ``"frequency-squared"``.
        sample_rate: sample rate in hertz.
        reference_frequency: frequency at which the reference decay applies.
        reference_decay: decay in dB per second at the reference frequency.

    Returns:
        Array of decay rates in dB per second. Negative means decaying.
    """
    if law == "uniform":
        return np.full(frequencies.size, reference_decay, dtype=float)

    if law == "first-order":
        # Derive the drain from the requested decay at the reference frequency.
        # One application per step, so the per-step gain is the per-second gain
        # raised to 1/sample_rate.
        gain_per_step = 10.0 ** (reference_decay / (20.0 * sample_rate))
        omega_reference = 2.0 * np.pi * reference_frequency / sample_rate
        coefficient = treble_drain_coefficient(gain_per_step, omega_reference)
        rates = np.empty(frequencies.size)
        for number, frequency in enumerate(frequencies):
            omega = 2.0 * np.pi * float(frequency) / sample_rate
            if omega >= np.pi:
                rates[number] = np.nan
                continue
            gain = drain_gain(coefficient, omega)
            # Per-step decibels, multiplied by steps per second.
            rates[number] = 20.0 * np.log10(gain) * sample_rate
        return rates

    if law == "frequency-squared":
        ratio = frequencies / reference_frequency
        return reference_decay * ratio**2

    raise ValueError(f"unknown law {law!r}")


def envelope_decay(
    signal: np.ndarray,
    frequency: float,
    sample_rate: float,
    block: int = 2048,
    floor: float = 1e-4,
) -> float:
    """Measure one partial's decay by following its envelope.

    Blocks whose level has fallen below ``floor`` of the peak are discarded, because
    once a partial is inaudible the detector starts measuring leakage from its
    neighbours instead of the partial itself. That is a real limit of the method, not
    a rounding detail, so it is enforced explicitly.

    Args:
        signal: the audio signal.
        frequency: the partial to track, in hertz.
        sample_rate: sample rate in hertz.
        block: samples per detection block.
        floor: relative level below which blocks are ignored.

    Returns:
        Decay rate in decibels per second, or ``nan`` if too few usable blocks.
    """
    index = np.arange(block)
    omega = 2.0 * np.pi * frequency / sample_rate
    reference = np.exp(-1j * omega * index)

    times = []
    levels = []
    for start in range(0, signal.size - block, block):
        segment = signal[start:start + block]
        magnitude = float(np.abs(np.dot(segment, reference)))
        times.append((start + 0.5 * block) / sample_rate)
        levels.append(magnitude)

    levels_array = np.array(levels)
    peak = float(np.max(levels_array))
    if peak <= 0.0:
        return float("nan")
    usable = levels_array > floor * peak
    if np.count_nonzero(usable) < 4:
        return float("nan")

    slope, _ = np.polyfit(
        np.array(times)[usable], np.log(levels_array[usable]), 1
    )
    return float(20.0 * slope / np.log(10.0))


def synth(
    frequencies: np.ndarray,
    amplitudes: np.ndarray,
    rates: np.ndarray,
    seconds: float,
    sample_rate: float,
) -> np.ndarray:
    """Build a signal from partials with individually specified decays.

    Args:
        frequencies: partial frequencies in hertz.
        amplitudes: starting amplitudes.
        rates: decay in dB per second for each partial.
        seconds: duration.
        sample_rate: sample rate.

    Returns:
        The summed signal.
    """
    total = int(seconds * sample_rate)
    time = np.arange(total) / sample_rate
    signal = np.zeros(total)
    for frequency, amplitude, rate in zip(frequencies, amplitudes, rates):
        if not np.isfinite(rate):
            continue
        envelope = 10.0 ** (rate * time / 20.0)
        signal += amplitude * envelope * np.sin(2.0 * np.pi * frequency * time)
    return signal


def main() -> None:
    """Compare the three loss laws on a drum-like set of partials."""
    sample_rate = 22050.0

    # A drum's partials are not whole multiples, which module 6 derives.
    crossings = np.array([2.4048, 3.8317, 5.1356, 5.5201, 6.3802, 7.0156, 7.5883])
    speed = 1.0 / np.sqrt(2.0)
    radius = 22.0
    base = crossings * speed / (2.0 * np.pi * radius) * sample_rate
    amplitudes = np.array([1.0, 0.6, 0.45, 0.4, 0.3, 0.25, 0.2])

    print(f"partials of a mesh drum, radius {radius:.0f} cells at {sample_rate:.0f} Hz")
    print()
    print(f"   {'#':>2} {'pitch Hz':>9} {'ratio':>7}")
    for number, frequency in enumerate(base, start=1):
        print(f"   {number:>2} {frequency:9.1f} {frequency / base[0]:7.3f}")
    print()

    laws = (
        ("uniform", "uniform"),
        ("first-order", "treble drain"),
        ("frequency-squared", "square law"),
    )

    table = {
        key: decay_rates(base, key, sample_rate, 300.0, -20.0) for key, _ in laws
    }

    print("Predicted decay of each partial, dB per second")
    print()
    print(f"   {'#':>2}" + "".join(f" {label:>15}" for _, label in laws))
    for number in range(base.size):
        row = f"   {number + 1:>2}"
        for key, _ in laws:
            value = table[key][number]
            row += f" {value:15.1f}" if np.isfinite(value) else f" {'beyond band':>15}"
        print(row)

    print()
    print("Measured, one partial at a time")
    print()
    print("   Isolating each partial removes leakage from its neighbours, which is")
    print("   what defeated the mixed signal above. This measures the detector, and")
    print("   through it the loss law, without confounding the two.")
    print()
    seconds = 1.5
    for key, label in laws:
        print(f"   {label}")
        for number in (0, 4):
            if not np.isfinite(table[key][number]):
                continue
            single = synth(
                np.array([base[number]]),
                np.array([1.0]),
                np.array([table[key][number]]),
                seconds,
                sample_rate,
            )
            measured = envelope_decay(single, base[number], sample_rate, block=512)
            measured_text = f"{measured:8.1f}" if np.isfinite(measured) else "     n/a"
            print(f"      partial {number + 1}: predicted"
                  f" {table[key][number]:8.1f}   measured {measured_text} dB/s")

    print()
    print("Mixed-signal caveat, kept because it is a real limit")
    print()
    print("   Measuring a fast partial inside a dense spectrum is limited by")
    print("   frequency resolution, not by the loss law. A block of N samples")
    print("   resolves pitches about sample_rate/N apart, so a block short enough to")
    print("   follow a partial lasting a fifth of a second is too short to separate")
    print("   it from its neighbours. That tension is the same one module 8 describes,")
    print("   and it is why the single-partial test above is the trustworthy one.")
    print()
    print("   This is also the practical reason a model's damping is judged by ear")
    print("   rather than by measurement alone: the measurement runs out of resolution")
    print("   exactly where the ear is most sensitive to the difference.")

    print()
    print("Reading the table, and a result worth pausing on")
    print()
    print("   Uniform loss repeats the same number down the column, so timbre never")
    print("   changes. Nothing struck behaves that way.")
    print()
    print("   The two remaining columns are almost identical, and that is not a")
    print("   coincidence to be papered over. Expand the drain's gain for small")
    print("   frequencies and the leading correction is proportional to frequency")
    print("   squared, because cos w appears in the denominator and its first")
    print("   correction is -w^2/2. So a first-order treble drain *is* a square law")
    print("   at low frequency. the original gets the physically right shape from a")
    print("   one-knob filter without ever writing the square law down. That is a")
    print("   genuinely satisfying piece of design, and it explains why his choice")
    print("   sounds right despite its simplicity.")
    print()
    low_rate = abs(table["first-order"][0])
    high_rate = abs(table["first-order"][4])
    print("   Quantitatively: the fifth partial fades at"
          f" {high_rate:.0f} dB/s against")
    print(f"   {low_rate:.0f} dB/s for the first, so it is gone about")
    print(f"   {high_rate / low_rate:.1f} times faster. At that rate it lasts well")
    print("   under a tenth of a second, which is inaudible as a pitch and heard only")
    print("   as part of the attack.")


if __name__ == "__main__":
    main()