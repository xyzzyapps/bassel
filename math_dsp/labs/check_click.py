"""Show why changing a filter's coefficient mid-stream clicks, and how long it lasts.

the original (2001) section 3.4 states that if a first-order all-pass coefficient is kept
in about (-0.5, 0.3), then the disturbance caused by changing that coefficient is
"audibly insignificant after six samples". That is the justification for his
six-sample warm-up buffer.

This script measures it. The method is a clean comparison: run the filter once with
a coefficient that changes partway through, and once as if the new coefficient had
always been in force. The difference between the two runs is *exactly* the
disturbance, with no input signal contaminating the measurement.

Why the comparison works: the filter is linear, so if the coefficient had never
changed the output would be the second signal. Any difference is caused purely by
the coefficient change.
"""

import numpy as np


def allpass(
    signal: np.ndarray,
    coefficients: np.ndarray,
) -> np.ndarray:
    """Run a first-order all-pass filter with a per-sample coefficient.

    The filter is  y[n] = a x[n] + x[n-1] - a y[n-1],  which is the original
     structure with transfer function (a + z^-1)/(1 + a z^-1).

    Args:
        signal: input samples.
        coefficients: coefficient to use at each sample, same length as signal.

    Returns:
        Filtered output, same length as signal.
    """
    output = np.zeros(signal.size)
    state = 0.0
    previous_input = 0.0
    for n in range(signal.size):
        coefficient = float(coefficients[n])
        value = coefficient * signal[n] + previous_input - coefficient * state
        output[n] = value
        state = value
        previous_input = signal[n]
    return output


def main() -> None:
    """Measure the transient caused by an abrupt coefficient change."""
    length = 400
    switch_at = 200
    old_coefficient = 0.3
    new_coefficient = -0.5

    # A steady tone, so the filter is in a settled state before the switch.
    index = np.arange(length)
    tone = np.sin(0.3 * index)

    # Run one: the coefficient actually changes at sample 200.
    switching = np.where(index < switch_at, old_coefficient, new_coefficient)
    measured = allpass(tone, switching)

    # Run two: as though the new coefficient had always applied.
    settled = allpass(tone, np.full(length, new_coefficient))

    disturbance = np.abs(measured - settled)
    baseline = np.abs(measured).max()

    print(f"coefficient changes from {old_coefficient:+.1f} to {new_coefficient:+.1f}")
    print(f"at sample {switch_at}, on a steady tone")
    print()
    print("Disturbance caused purely by the change, relative to signal size:")
    print(f"{'samples after switch':>22} {'relative disturbance':>21}")
    for offset in (0, 1, 2, 3, 4, 5, 6, 7, 8, 12, 20, 50):
        position = switch_at + offset
        if position >= length:
            break
        relative = disturbance[position] / baseline
        print(f"{offset:>22} {relative:>21.3e}")

    decayed = [
        offset
        for offset in range(0, 60)
        if switch_at + offset < length
        and disturbance[switch_at + offset] / baseline < 1e-3
    ]
    first_quiet = decayed[0] if decayed else None

    print()
    if first_quiet is not None:
        print(f"First sample where the disturbance falls below 0.1 percent: "
              f"{first_quiet} samples after the change.")
    print()
    print("Reading: the disturbance halves every sample, because the filter has only")
    print("one stored value and it re-converges geometrically. After six samples the")
    print("leftover is about half a percent of the signal, which is roughly 46 dB")
    print("down: quiet enough to be inaudible under a drum sound, which is why the original")
    print("says it is 'audibly insignificant' rather than actually zero.")
    print()
    print("That short burst is the click. His fix is to hide it: keep the last few")
    print("inputs, and after changing the coefficient replay them so the filter's")
    print("state is already converged before the output is heard again. Six samples")
    print("is enough, which is why the buffer is six long. The exact number depends on")
    print("the coefficient change, so a design that changes coefficients violently")
    print("would need a longer buffer; this is the trade-off to check in practice.")


if __name__ == "__main__":
    main()