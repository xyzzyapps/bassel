"""Verify the lossy-waveguide design rules of the original (2001), section 4.1.4.

the original puts a first-order low-pass element inside the waveguide loop and
tunes it so a chosen mode decays at a chosen rate in decibels per second.
There is a trap in this design, and the original quietly steps around it: the
filter is not only a volume control, it also *delays*. So a loop whose
physical length is L samples actually resonates at a lower pitch than
1/(L samples). the original handles this by solving for the guide length *after*
choosing the filter (equation 4.1.24). We reproduce both the naive mistake and
the correct fix, so the reason for that equation is visible rather than
asserted.

Design chain, all from the original:

    L_a   loss per round trip   = L(w) / (round trips per second)   eq 4.1.19
    G     gain per round trip   = 10 ** (L_a / 20)                  eq 4.1.20
    a     filter coefficient    = root of a quadratic in G, w       eq 4.1.21
    D     filter's own delay    = -angle(H)/w                       eq 4.1.22
    L     guide length          = round(fs/f0 - D)                  eq 4.1.24

Measurement is done by quadrature detection: correlate the output against a
sine and cosine at the mode frequency, take the magnitude of the resulting
complex pair, and fit a straight line to its logarithm. That reads a decay
slope without being fooled by the waveform's peaks.
"""

import numpy as np


def lowpass_response(coefficient: float, omega: float) -> complex:
    """Return H(e^{j omega}) = (1 + a) / (1 + a e^{-j omega}).

    This is the original equation F.30.

    Args:
        coefficient: filter coefficient a with |a| < 1.
        omega: angular frequency in radians per sample.

    Returns:
        Complex frequency response.
    """
    return (1.0 + coefficient) / (1.0 + coefficient * np.exp(-1j * omega))


def lowpass_delay(coefficient: float, omega: float) -> float:
    """Return the phase delay of the low-pass element in samples.

    The filter slows the loop down as well as damping it. Ignoring this is the
    naive mistake; accounting for it is equation 4.1.22 / 4.1.24.

    Args:
        coefficient: filter coefficient a.
        omega: angular frequency in radians per sample.

    Returns:
        Phase delay in samples, defined as -angle(H)/omega.
    """
    return float(-np.angle(lowpass_response(coefficient, omega)) / omega)


def coefficient_for_gain(gain: float, omega: float) -> float:
    """Solve the original equation 4.1.21 for the stable low-pass coefficient.

    Args:
        gain: desired magnitude at ``omega``, with 0 < gain <= 1.
        omega: angular frequency in radians per sample.

    Raises:
        ValueError: if neither root of the quadratic is stable.

    Returns:
        The unique coefficient a satisfying |a| < 1.
    """
    g2 = gain * gain
    qa = g2 - 1.0
    qb = 2.0 * (g2 * np.cos(omega) - 1.0)
    qc = g2 - 1.0
    discriminant = np.sqrt(qb * qb - 4.0 * qa * qc)
    roots = [(-qb + sign * discriminant) / (2.0 * qa) for sign in (1.0, -1.0)]
    stable = [root for root in roots if abs(root) < 1.0]
    if len(stable) != 1:
        raise ValueError(f"expected exactly one stable root, got {roots}")
    return float(stable[0])


def run_loop(loop_length: int, coefficient: float, drive: np.ndarray) -> np.ndarray:
    """Run a delay loop containing one first-order low-pass element.

    The filter is  y[n] = (1 + a) x[n] - a y[n-1].

    Args:
        loop_length: delay in samples.
        coefficient: low-pass coefficient a with |a| < 1.
        drive: input signal added at the loop input each sample.

    Returns:
        The signal observed at the loop output, same length as ``drive``.
    """
    total = drive.size
    output = np.zeros(total)
    delay_line = np.zeros(loop_length)
    write_index = 0
    filter_state = 0.0
    gain = 1.0 + coefficient

    for n in range(total):
        incoming = delay_line[write_index]
        filtered = gain * incoming - coefficient * filter_state
        filter_state = filtered
        output[n] = incoming
        delay_line[write_index] = float(drive[n]) + filtered
        write_index = (write_index + 1) % loop_length

    return output


def measure_mode(
    signal: np.ndarray,
    omega: float,
    start: int,
    stop: int,
    sample_rate: float,
    block: int = 2048,
) -> tuple:
    """Measure one mode's frequency and decay by quadrature detection.

    Args:
        signal: the loop output.
        omega: angular frequency of the mode in radians per sample.
        start: first sample of the analysis window.
        stop: one past the last sample of the analysis window.
        sample_rate: sample rate in hertz, used to express decay per second.
        block: number of samples per detection block.

    Returns:
        Tuple of (amplitude, decay in decibels per second). The amplitude is the
        average magnitude over the analysis window.
    """
    times = []
    amplitudes = []
    index = np.arange(block)
    reference = np.exp(-1j * omega * index)

    position = start
    while position + block <= stop:
        segment = signal[position:position + block]
        detected = np.dot(segment, reference)
        amplitudes.append(float(np.abs(detected)))
        times.append((position + 0.5 * block) / sample_rate)
        position += block

    times_array = np.array(times)
    amplitudes_array = np.array(amplitudes)
    keep = amplitudes_array > 1e-18
    slope, intercept = np.polyfit(times_array[keep], np.log(amplitudes_array[keep]), 1)
    decay_per_second = 20.0 * slope / np.log(10.0)
    return float(np.exp(intercept)), float(decay_per_second)


def main() -> None:
    """Show the naive design failing, then the corrected design working."""
    sample_rate = 22050.0
    target_frequency = 344.53125  # 22050 / 64
    target_decay = -30.0

    print(f"sample rate     {sample_rate:.0f} Hz")
    print(f"wanted pitch    {target_frequency:.2f} Hz")
    print(f"wanted decay    {target_decay:+.1f} dB/s")
    print()

    omega = 2.0 * np.pi * target_frequency / sample_rate
    loss_per_round_trip = target_decay / target_frequency
    gain_needed = 10.0 ** (loss_per_round_trip / 20.0)
    coefficient = coefficient_for_gain(gain_needed, omega)
    delay = lowpass_delay(coefficient, omega)

    print("Step 1. Design the filter from the wanted pitch and decay")
    print(f"   rounds per second      {target_frequency:.4f}")
    print(f"   loss per round trip    {loss_per_round_trip:+.6f} dB")
    print(f"   gain per round trip    {gain_needed:.8f}")
    print(f"   coefficient a          {coefficient:+.6f}")
    print(f"   filter delay D         {delay:.4f} samples")
    print(f"   guide length L+?       {sample_rate / target_frequency:.4f} samples needed in total")
    print()

    # ---- the naive build: use the plain 64-sample guide -------------------
    naive_length = 64
    naive_effective = naive_length + delay
    naive_pitch = sample_rate / naive_effective
    print("Step 2. Naive build: 64-sample guide, filter fitted afterwards")
    print(f"   guide length           {naive_length} samples")
    print(f"   real loop is           {naive_length} + {delay:.3f} = {naive_effective:.3f} samples")
    print(f"   so it actually sings   {naive_pitch:.2f} Hz, not {target_frequency:.2f} Hz")
    print(f"   pitch error            {100.0 * (naive_pitch - target_frequency) / target_frequency:+.2f} %")
    print()

    # ---- the corrected build: solve for the guide length -----------------
    corrected_length = int(round(sample_rate / target_frequency - delay))
    corrected_effective = corrected_length + delay
    corrected_pitch = sample_rate / corrected_effective
    print("Step 3. Corrected build: solve eq 4.1.24 for the guide length")
    print(f"   guide length           {corrected_length} samples")
    print(f"   real loop is           {corrected_length} + {delay:.3f} = {corrected_effective:.3f} samples")
    print(f"   so it actually sings   {corrected_pitch:.2f} Hz")
    print(f"   pitch error            {100.0 * (corrected_pitch - target_frequency) / target_frequency:+.2f} %")
    print()

    # ---- measure the corrected loop --------------------------------------
    seconds = 4.0
    drive_seconds = 0.6
    total = int(seconds * sample_rate)
    drive_samples = int(drive_seconds * sample_rate)
    time = np.arange(total) / sample_rate
    drive = np.zeros(total)
    drive[:drive_samples] = np.sin(2.0 * np.pi * corrected_pitch * time[:drive_samples])

    output = run_loop(corrected_length, coefficient, drive)
    amplitude, measured_decay = measure_mode(
        output,
        omega,
        start=drive_samples + 2048,
        stop=int(3.6 * sample_rate),
        sample_rate=sample_rate,
    )
    print("Step 4. Drive the corrected loop and measure what it really does")
    print(f"   measured decay         {measured_decay:+.2f} dB/s")
    print(f"   wanted decay           {target_decay:+.2f} dB/s")
    error = 100.0 * (measured_decay - target_decay) / target_decay
    print(f"   error                  {error:+.2f} %")
    print()

    # ---- the physical point: loss grows with frequency -------------------
    print("Step 5. Same filter, several modes. Loss must grow with frequency")
    print(f"   {'mode':>5} {'pitch Hz':>9} {'gain/trip':>10} {'dB/trip':>9} {'dB/s':>9}")
    for harmonic in (1, 2, 3, 5, 8, 13):
        mode_omega = 2.0 * np.pi * harmonic * corrected_pitch / sample_rate
        if mode_omega >= np.pi:
            continue
        mode_gain = abs(lowpass_response(coefficient, mode_omega))
        db_per_trip = 20.0 * np.log10(mode_gain)
        print(
            f"   {harmonic:>5} {harmonic * corrected_pitch:9.1f} {mode_gain:10.6f}"
            f" {db_per_trip:9.4f} {db_per_trip * corrected_pitch:9.1f}"
        )
    print()
    print("Reading: the higher the mode, the faster it dies. That ordering is what")
    print("the ear hears as a struck material rather than a synthetic beep, and it")
    print("is the whole reason a filter sits inside the loop.")


if __name__ == "__main__":
    main()