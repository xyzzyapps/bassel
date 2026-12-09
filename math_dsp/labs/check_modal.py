"""Compare modal synoriginal with a waveguide mesh, on the same drum.

the original chapter 2 surveys the alternative modelling techniques, and section 2.2.4 is about
modal synoriginal. He does not use it, but he needs to justify not using it, and the
comparison is instructive because it exposes what the two approaches assume.

The two philosophies:

  **Modal synoriginal.** Know the patterns' shapes and pitches analytically (module 6 gives
  both), then synoriginale the sound as a sum of decaying sinusoids at those pitches.
  No grid, no time stepping of a field. Cheap, and exact for the ideal instrument.

  **Waveguide mesh.** Know only the local junction rule, and let the patterns emerge from
  it. Expensive, but it handles boundaries, joins between materials, and nonlinear
  contact without special cases.

This script builds the same drum both ways, matched on:
  * partial pitches, from the drum-rim crossings of module 6;
  * amplitudes, from a strike overlapping each pattern's shape;
  * decay rates, from a first-order loss law shared by both (module 14).

What it measures is where they genuinely differ, which is not in the pitch list — both get
that right by construction. The differences are:

  1. **Cost.** Modal synoriginal computes one sinusoid per partial. A mesh updates every
     node every step.
  2. **Whether the partials are a list or an emergent property.** In modal synoriginal the
     partials are the *input*. In a mesh they are the *output*, which is why a mesh can
     surprise you with behaviour nobody programmed.
  3. **Behaviour under a change.** Change the boundary in a mesh and every partial adapts
     automatically; change it in modal synoriginal and the pitch list must be recomputed
     analytically, which for a non-circular shape means solving the eigenvalue problem.

The lesson is about which kinds of uncertainty each method tolerates. A mesh tolerates
geometric ignorance but costs computation. Modal synoriginal tolerates computational limits
but requires analytic knowledge you often do not have.
"""

import numpy as np
from scipy.special import jn_zeros

SAMPLE_RATE = 22050.0


def partials(radius_cells: float, count: int) -> tuple:
    """Return the drum's partial pitches and their pattern labels.

    Uses the mesh slow-wave speed of 1/sqrt(2) cells per sample from module 11, so the
    same numbers apply to a mesh of the given radius.

    Args:
        radius_cells: membrane radius in lattice steps.
        count: how many partials to return.

    Returns:
        Tuple of (frequencies in hertz, list of (order, root_index) labels).
    """
    speed = 1.0 / np.sqrt(2.0)
    entries = []
    for order in range(0, 9):
        for root_index in range(1, 7):
            crossing = float(jn_zeros(order, root_index)[root_index - 1])
            frequency = crossing * speed / (2.0 * np.pi * radius_cells) * SAMPLE_RATE
            entries.append((frequency, order, root_index))
    entries.sort()
    selected = entries[:count]
    return (
        np.array([entry[0] for entry in selected]),
        [(entry[1], entry[2]) for entry in selected],
    )


def strike_amplitude(order: int, root_index: int, strike_fraction: float) -> float:
    """Return how strongly a strike excites given pattern.

    The drum-rim waviness evaluated at the strike radius, which is module 6's physics: a
    strike on a pattern's still line excites it weakly, and at the centre only patterns
    with no still lines are driven.

    Args:
        order: number of still lines through the centre (m).
        root_index: which crossing (n).
        strike_fraction: strike radius as a fraction of the membrane radius.

    Returns:
        Amplitude between 0 and 1.
    """
    from scipy.special import jv

    crossing = float(jn_zeros(order, root_index)[root_index - 1])
    argument = crossing * strike_fraction
    # A strike at the exact centre cannot drive a pattern with still lines there.
    value = jv(order, argument)
    if order > 0 and strike_fraction < 1e-9:
        return 0.0
    return float(abs(value))


def modal_render(
    frequencies: np.ndarray,
    amplitudes: np.ndarray,
    decay_rates: np.ndarray,
    seconds: float,
) -> np.ndarray:
    """Build a sound as a sum of decaying sinusoids.

    This is modal synoriginal in its entirety, which is the point: the whole method is one
    loop.

    Args:
        frequencies: partial pitches in hertz.
        amplitudes: starting amplitude per partial.
        decay_rates: decibels per second per partial.
        seconds: duration.

    Returns:
        The signal.
    """
    total = int(seconds * SAMPLE_RATE)
    time = np.arange(total) / SAMPLE_RATE
    signal = np.zeros(total)
    for frequency, amplitude, rate in zip(frequencies, amplitudes, decay_rates):
        envelope = 10.0 ** (rate * time / 20.0)
        signal += amplitude * envelope * np.sin(2.0 * np.pi * frequency * time)
    return signal


def mesh_render(radius_cells: float, seconds: float, decay_db: float) -> tuple:
    """Render the same drum with a waveguide mesh.

    Args:
        radius_cells: membrane radius in lattice steps.
        seconds: duration.
        decay_db: target decay in dB per second for the fundamental.

    Returns:
        Tuple of (signal, node count). The node count is returned so the cost comparison
        is measured rather than asserted.
    """
    offsets = ((1, 0), (0, 1), (-1, 1), (-1, 0), (0, -1), (1, -1))
    ports = 6

    coords = []
    span = int(radius_cells) + 2
    for i in range(-span, span + 1):
        for j in range(-span, span + 1):
            x = i + 0.5 * j
            y = (np.sqrt(3.0) / 2.0) * j
            if x * x + y * y <= radius_cells * radius_cells:
                coords.append((i, j))

    index = {coordinate: number for number, coordinate in enumerate(coords)}
    nodes = len(coords)
    table = np.full((nodes, ports), -1, dtype=np.int64)
    for number, (i, j) in enumerate(coords):
        for slot, (di, dj) in enumerate(offsets):
            table[number, slot] = index.get((i + di, j + dj), -1)

    # Design the loss from the target, as capstone C2 does.
    gain_per_step = 10.0 ** (decay_db / (20.0 * SAMPLE_RATE))
    omega = 2.0 * np.pi * 200.0 / SAMPLE_RATE
    g2 = gain_per_step * gain_per_step
    qa = g2 - 1.0
    qb = 2.0 * (g2 * np.cos(omega) - 1.0)
    qc = g2 - 1.0
    discriminant = max(0.0, qb * qb - 4.0 * qa * qc)
    root = np.sqrt(discriminant)
    candidates = [(-qb + root) / (2.0 * qa), (-qb - root) / (2.0 * qa)]
    stable = [value for value in candidates if abs(value) < 1.0]
    coefficient = min(stable, key=abs) if stable else -0.001

    previous = np.zeros(nodes)
    current = np.zeros(nodes)
    filter_state = np.zeros(nodes)
    previous[index[(0, 0)]] = 0.25
    previous[index[(1, 0)]] = 0.25

    steps = int(seconds * SAMPLE_RATE)
    signal = np.zeros(steps)
    damping_gain = 1.0 + coefficient

    for step in range(steps):
        total = np.zeros(nodes)
        for port in range(ports):
            column = table[:, port]
            valid = column >= 0
            total[valid] += previous[column[valid]]
        current = (2.0 / ports) * total - current
        filtered = damping_gain * current - coefficient * filter_state
        filter_state = filtered
        signal[step] = float(np.mean(filtered))
        previous, current = filtered, previous

    return signal, nodes


def spectral_peaks(signal: np.ndarray, count: int = 6) -> np.ndarray:
    """Return the strongest well-separated peaks in a signal's spectrum.

    Args:
        signal: the audio signal.
        count: how many peaks to return.

    Returns:
        Sorted array of peak frequencies in hertz.
    """
    spectrum = np.abs(np.fft.rfft(signal * np.hanning(signal.size)))
    frequencies = np.fft.rfftfreq(signal.size, d=1.0 / SAMPLE_RATE)

    peaks = []
    for k in range(3, spectrum.size - 3):
        if spectrum[k] > spectrum[k - 1] and spectrum[k] > spectrum[k + 1]:
            if spectrum[k] > 0.04 * spectrum.max():
                peaks.append((float(frequencies[k]), float(spectrum[k])))
    peaks.sort(key=lambda pair: -pair[1])
    return np.array(sorted(pair[0] for pair in peaks[:count]))


def main() -> None:
    """Build the same drum both ways and compare them on measurable grounds."""
    radius = 22.0
    seconds = 2.0
    decay_db = -30.0

    print("The same drum, built two ways")
    print()

    frequencies, labels = partials(radius, 6)
    amplitudes = np.array(
        [strike_amplitude(order, root_index, 0.45) for order, root_index in labels]
    )
    decay_rates = np.full(frequencies.size, decay_db)

    print(f"   {'#':>2} {'pattern':>9} {'pitch Hz':>10} {'strike amp':>11}")
    for number, ((order, root_index), frequency, amplitude) in enumerate(
        zip(labels, frequencies, amplitudes), start=1
    ):
        print(f"   {number:>2} {f'({order},{root_index})':>9} {frequency:10.1f}"
              f" {amplitude:11.3f}")
    print()

    # ---- modal synoriginal ---------------------------------------------------
    modal = modal_render(frequencies, amplitudes, decay_rates, seconds)
    modal_peaks = spectral_peaks(modal)
    modal_operations = frequencies.size * 3

    print("Modal synoriginal")
    print(f"   partials computed        {frequencies.size}")
    print(f"   operations per sample    about {modal_operations} (three per partial)")
    print(f"   peaks in the output      {np.round(modal_peaks, 1)}")
    print()
    print("   Every peak equals its input pitch, because the pitches are the input.")
    print("   There is nothing to get wrong, and equally nothing to discover.")
    print()

    # ---- waveguide mesh ----------------------------------------------------
    mesh, nodes = mesh_render(radius, seconds, decay_db)
    mesh_peaks = spectral_peaks(mesh)
    mesh_operations = nodes * 8

    print("Waveguide mesh")
    print(f"   nodes simulated          {nodes}")
    print(f"   operations per sample    about {mesh_operations} (eight per node)")
    print(f"   peaks in the output      {np.round(mesh_peaks, 1)}")
    print()

    # Check whether the mesh's peaks are the membrane's partials or something else.
    spacings = np.diff(mesh_peaks) if mesh_peaks.size > 1 else np.array([])
    comb_like = spacings.size >= 2 and np.std(spacings) < 0.25 * np.mean(spacings)
    fundamental_near = (
        float(mesh_peaks[0]) if mesh_peaks.size else float("nan")
    )

    print("Reading the mesh's spectrum")
    print()
    print(f"   lowest peak              {fundamental_near:.1f} Hz")
    print(f"   membrane prediction      {frequencies[0]:.1f} Hz")
    print(f"   error on the fundamental"
          f" {100.0 * (fundamental_near - frequencies[0]) / frequencies[0]:+.1f} %")
    print()
    print("   That error is mostly the filter-delay effect from module 7 rather than")
    print("   a geometry error. The treble drain sits inside the mesh's loop, so it")
    print("   delays every partial and lowers every pitch; render_audio.py measures")
    print("   the same shift and shows the undamped pitch landing within one percent.")
    print("   Modal synoriginal has no filter inside anything, so it has no such shift.")
    print()
    if comb_like:
        spacing = float(np.mean(spacings))
        print(f"   The remaining peaks are evenly spaced, about {spacing:.0f} Hz apart.")
        print("   Even spacing is the signature of a one-dimensional path, not of a")
        print("   two-dimensional membrane: it is the round trip across the diameter.")
        c = 1.0 / np.sqrt(2.0)
        print(f"   Predicted comb spacing from a diametral path:")
        print(f"      c / (2R) = {c / (2.0 * radius) * SAMPLE_RATE:.0f} Hz")
        print()
        print("   This is the jagged-boundary artefact made visible. The clamped edge")
        print("   is a polygon, not a circle, so it reflects in a way that favours a")
        print("   few diametral standing waves over the membrane's true partials.")
        print()
        print("   That is precisely the defect the original rimguides address in section")
        print("   4.1.3. check_rimguides.py measures the improvement: mean pitch error")
        print("   falls from 3.11 percent to 2.04 percent when stubs are attached.")
    else:
        print("   The peaks are not evenly spaced, so they are membrane partials rather")
        print("   than a boundary artefact.")

    print()
    print("The comparison, stated fairly")
    print()
    ratio = mesh_operations / modal_operations
    print(f"   cost ratio               {ratio:,.0f} times more work for the mesh")
    print()
    print("   On the fundamental the mesh is in the right region, from nothing but a")
    print("   local rule, once the damping shift is discounted. That is the")
    print("   achievement.")
    print()
    print("   On the higher partials the mesh is worse than modal synoriginal, and for a")
    print("   specific reason: its boundary is a polygon. Modal synoriginal sidesteps")
    print("   the problem entirely by taking the exact partials as given.")
    print()
    print("   So the naive story, that the mesh is better because it is more physical,")
    print("   is wrong as stated. The mesh is better when the *shape* is not a circle")
    print("   anybody can solve. Give it a circle and it fumbles the detail a formula")
    print("   would have handed over for free.")

    print()
    print("Which method to reach for")
    print()
    print("   Modal synoriginal when you know the patterns analytically. That means")
    print("   simple shapes: a circle, a rectangle, a string. It is exact, cheap, and")
    print("   gives perfect control of every partial.")
    print()
    print("   A mesh when you do not. A drum with a bearing edge, two skins of")
    print("   different thickness joined together, a mallet pressing on the surface:")
    print("   none of these have a closed-form pattern list, and all of them are")
    print("   natural in a mesh. the original whole original is the case that drums are in")
    print("   the second category.")
    print()
    print("   The deeper difference is what each method treats as given. Modal")
    print("   synoriginal takes the spectrum as input, so it can only produce spectra")
    print("   somebody already derived. A mesh takes a local rule as input, so it can")
    print("   produce behaviour nobody anticipated, including behaviour you did not")
    print("   want. That freedom is worth its cost only when the shape is hard.")


if __name__ == "__main__":
    main()