"""Turn a signal into an ingredient list, and show what a taper does.

the original (2001) builds his spectrum plots with a Hanning taper and 50 percent
overlap (section 4.1.4), then reads decay rates off them. This script explains
each of those choices by measurement:

  * The ingredient list (spectrum) finds a tone's pitch precisely when the tone
    completes a whole number of cycles in the analysed block.
  * If it does not, energy leaks into neighbouring entries. That smear is not a
    property of the sound, it is a property of looking at a cut-off piece.
  * A smooth taper to zero at both ends greatly reduces the leak.
  * Reading decay from a pitch-over-time picture gives the same rate the design
    equations asked for.
"""

import numpy as np


def ingredient_list(signal: np.ndarray, taper: bool) -> np.ndarray:
    """Return the magnitude ingredient list of a real signal.

    Args:
        signal: the block of samples to analyse.
        taper: whether to apply a smooth Hanning taper first.

    Returns:
        Magnitude spectrum, one entry per non-negative frequency.
    """
    block = signal * np.hanning(signal.size) if taper else signal
    return np.abs(np.fft.rfft(block))


def leak_ratio(spectrum: np.ndarray, centre: int, span: int) -> float:
    """Return how much energy sits outside a narrow band around a peak.

    Args:
        spectrum: magnitude spectrum.
        centre: index of the main entry.
        span: half-width of the band counted as "the tone itself".

    Returns:
        Ratio of energy outside the band to energy inside it.
    """
    low = max(0, centre - span)
    high = min(spectrum.size, centre + span + 1)
    inside = float(np.sum(spectrum[low:high] ** 2))
    total = float(np.sum(spectrum**2))
    return (total - inside) / inside if inside > 0 else float("inf")


def main() -> None:
    """Compare tapers, then measure a decay from a pitch-over-time picture."""
    sample_rate = 1000.0
    block = 512

    print("Part 1. A tone that does NOT fit the block exactly")
    print("   (a whole number of cycles would land exactly on one entry)")
    index = np.arange(block)
    # 100.7 Hz in a 512-sample block at 1000 Hz is deliberately not a whole
    # number of cycles, which is the realistic case.
    tone = np.cos(2.0 * np.pi * 100.7 * index / sample_rate)

    raw = ingredient_list(tone, taper=False)
    tapered = ingredient_list(tone, taper=True)
    peak_raw = int(np.argmax(raw))
    peak_tapered = int(np.argmax(tapered))

    print(f"   leak without taper: {10 * np.log10(leak_ratio(raw, peak_raw, 1)):6.1f} dB above the tone")
    print(f"   leak with taper:    {10 * np.log10(leak_ratio(tapered, peak_tapered, 3)):6.1f} dB above the tone")
    print("   The taper trades a slightly wider peak for a far quieter skirt.")
    print("   That is the whole reason a window exists.")

    print()
    print("Part 2. Read a decay rate from a pitch-over-time picture")
    # A tone with amplitude falling 30 dB per second, as in the original design.
    seconds = 2.0
    sample_rate = 22050.0
    frequency = 344.53
    total = int(seconds * sample_rate)
    times = np.arange(total) / sample_rate
    envelope = 10.0 ** ((-30.0 / 20.0) * times)
    signal = envelope * np.sin(2.0 * np.pi * frequency * times)

    slice_length = 1024
    hop = slice_length // 2
    centres = []
    levels = []
    for start in range(0, total - slice_length, hop):
        piece = signal[start:start + slice_length] * np.hanning(slice_length)
        spectrum = np.abs(np.fft.rfft(piece))
        frequencies = np.fft.rfftfreq(slice_length, d=1.0 / sample_rate)
        band = np.abs(frequencies - frequency) < 40.0
        if not np.any(band):
            continue
        level = float(spectrum[band].max())
        centres.append((start + slice_length / 2) / sample_rate)
        levels.append(level)

    centres_array = np.array(centres)
    levels_array = np.array(levels)
    keep = levels_array > 0
    slope, _ = np.polyfit(centres_array[keep], np.log(levels_array[keep]), 1)
    measured = 20.0 * slope / np.log(10.0)

    print(f"   designed decay  {-30.00:+.2f} dB/s")
    print(f"   measured decay  {measured:+.2f} dB/s")
    print(f"   error           {100.0 * (measured + 30.0) / -30.0:+.2f} %")
    print()
    print("Reading: chopping the signal into overlapping slices, tapering each one,")
    print("and tracking the level of the pitch entry over time recovers the decay")
    print("rate. Overlapping by half is what keeps the time steps smooth, since each")
    print("taper fades out at its own edges. This is exactly the original method for")
    print("producing the waterfall plots of section 4.1.4.")


if __name__ == "__main__":
    main()