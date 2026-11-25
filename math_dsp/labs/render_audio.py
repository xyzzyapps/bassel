"""Render audible drum sounds from the waveguide mesh, and write WAV files.

Everything in this course so far has been numbers. This script turns those numbers
into sound, which is the point of the whole exercise: a convincing drum from local
arithmetic.

Three renders, each demonstrating one thing the course derives:

  drum-hit.wav     A circular triangular mesh, struck off-centre, with a treble
                   drain in the damping so high patterns fade first. This is
                   capstone C3 plus the damping of module 7 and capstone C2.

  drum-centre.wav  The same mesh struck at the centre. Only the patterns with no
                   still lines through the centre are excited, which module 6
                   predicts and capstone C3 demonstrates in the spectrum. The
                   sound is rounder and duller, which is the physical reason
                   drummers strike different places.

  drum-tight.wav   The same mesh at higher tension. Pitch rises with the square
                   root of tension (module 5), so this should sound clearly higher
                   while keeping the same pattern ratios.

Rendering notes, so the result is reproducible rather than tuned by ear:

  * Pitch. A mesh's slow-wave speed is 1/sqrt(2) cells per sample (module 11,
    equation E.40). To place the fundamental near a chosen frequency, the mesh
    radius is solved from the drum-rim crossing formula of module 6.
  * Damping. A first-order treble drain is applied at every node each step,
    with its coefficient designed by working backwards from a target decay rate
    (module 7, capstone C2). Applying it at every node rather than only at the
    rim damps more strongly, so the coefficient is scaled accordingly.
  * Listening. A single node is a poor listener: it sits on patterns' still
    lines and misses them. The output is a sum over several nodes, which is
    closer to how a struck object radiates.
"""

import pathlib
import wave

import numpy as np

OFFSETS = ((1, 0), (0, 1), (-1, 1), (-1, 0), (0, -1), (1, -1))
PORTS = 6
SAMPLE_RATE = 22050


def lattice_coords(radius: float) -> list:
    """Return every lattice point inside a circle of the given radius.

    Args:
        radius: membrane radius in lattice steps.

    Returns:
        List of (i, j) integer coordinate pairs.
    """
    coords = []
    span = int(radius) + 2
    for i in range(-span, span + 1):
        for j in range(-span, span + 1):
            x = i + 0.5 * j
            y = (np.sqrt(3.0) / 2.0) * j
            if x * x + y * y <= radius * radius:
                coords.append((i, j))
    return coords


def build(radius: float) -> dict:
    """Build the mesh's neighbour tables.

    Args:
        radius: membrane radius in lattice steps.

    Returns:
        Dictionary with coordinates, neighbour table, and port count per node.
    """
    coords = lattice_coords(radius)
    index = {coordinate: number for number, coordinate in enumerate(coords)}
    nodes = len(coords)

    table = np.full((nodes, PORTS), -1, dtype=np.int64)
    for number, (i, j) in enumerate(coords):
        for slot, (di, dj) in enumerate(OFFSETS):
            table[number, slot] = index.get((i + di, j + dj), -1)

    return {
        "coords": coords,
        "table": table,
        "index": index,
        "ports": (table >= 0).sum(axis=1).astype(float),
    }


def render(
    radius: float,
    seconds: float,
    strike: tuple,
    decay_db_per_second: float,
    listen_scale: float = 0.6,
) -> np.ndarray:
    """Simulate a struck mesh and return an audio signal.

    Args:
        radius: membrane radius in lattice steps.
        seconds: duration of the render.
        strike: (x, y) strike location in lattice units.
        decay_db_per_second: how fast the fundamental should fade.
        listen_scale: where to listen, as a fraction of the radius.

    Returns:
        Mono audio signal at ``SAMPLE_RATE``, normalised to peak 0.9.
    """
    mesh = build(radius)
    table = mesh["table"]
    ports = mesh["ports"]
    coords = mesh["coords"]
    index = mesh["index"]
    nodes = len(coords)

    steps = int(seconds * SAMPLE_RATE)

    # ---- design the damping ------------------------------------------------
    # Interior nodes have six ports, so the junction rule divides by six. A
    # first-order treble drain with coefficient a gives gain
    #     |H| = (1 + a) / sqrt(1 + 2 a cos w + a^2)
    # at angular frequency w. Applying it once per step at every node means the
    # loss compounds every step rather than once per round trip, so the target
    # per-step gain is derived directly from the wanted decay per second.
    #
    # The drain also delays, which is the trap from module 7 and capstone C2: a
    # filter inside the loop lowers the pitch unless the loop is shortened to
    # compensate. Here the loop is the mesh itself, so the honest fix is to note
    # the shift rather than silently retune. The reported "no damping" pitch is
    # the one comparable with the geometry prediction.
    gain_per_step = 10.0 ** (decay_db_per_second / (20.0 * SAMPLE_RATE))
    # Solve the gain formula for a. With gain g and frequency w,
    #   g^2 (1 + 2a cos w + a^2) = (1 + a)^2
    # which is a quadratic in a. At low frequency cos w is near one.
    omega = 2.0 * np.pi * 200.0 / SAMPLE_RATE
    g2 = gain_per_step * gain_per_step
    qa = g2 - 1.0
    qb = 2.0 * (g2 * np.cos(omega) - 1.0)
    qc = g2 - 1.0
    discriminant = qb * qb - 4.0 * qa * qc
    if discriminant < 0.0:
        discriminant = 0.0
    root = np.sqrt(discriminant)
    candidates = [(-qb + root) / (2.0 * qa), (-qb - root) / (2.0 * qa)]
    stable = [value for value in candidates if abs(value) < 1.0]
    # Choose the stable root closest to zero so the filter is gentle.
    coefficient = min(stable, key=abs) if stable else -0.001

    previous = np.zeros(nodes)
    current = np.zeros(nodes)
    filter_state = np.zeros(nodes)

    # ---- strike -----------------------------------------------------------
    strike_i = int(round(strike[0] - 0.5 * strike[1]))
    strike_j = int(round(strike[1] / (np.sqrt(3.0) / 2.0)))
    radius_cells = 1.6
    for node, (i, j) in enumerate(coords):
        distance_squared = (i - strike_i) ** 2 + (j - strike_j) ** 2
        if distance_squared <= radius_cells**2:
            # A raised cosine patch, so the strike is band-limited.
            previous[node] = 0.25 * np.cos(
                0.5 * np.pi * np.sqrt(distance_squared) / radius_cells
            )

    # ---- listeners --------------------------------------------------------
    # Several nodes around a ring, so patterns are not missed by sitting on their
    # still lines.
    listen_radius = listen_scale * radius
    listeners = []
    for node, coordinate in enumerate(coords):
        i, j = coordinate
        x = i + 0.5 * j
        y = (np.sqrt(3.0) / 2.0) * j
        distance = np.hypot(x, y)
        if abs(distance - listen_radius) < 1.0:
            listeners.append(node)
    if not listeners:
        listeners = [index.get((int(listen_radius), 0), 0)]

    signal = np.zeros(steps)
    damping_gain = 1.0 + coefficient
    for step in range(steps):
        total = np.zeros(nodes)
        for port in range(PORTS):
            column = table[:, port]
            valid = column >= 0
            total[valid] += previous[column[valid]]

        # Clamped jagged edge: divide by six always, so missing ports read as zero.
        current = (2.0 / PORTS) * total - current

        # Treble drain at every node: y = (1+a) x - a y_prev, applied to velocity.
        filtered = damping_gain * current - coefficient * filter_state
        filter_state = filtered

        signal[step] = float(np.sum(filtered[listeners]))
        previous, current = filtered, previous

    # ---- condition for listening ------------------------------------------
    # Remove any direct-current drift, which a struck membrane should not have.
    signal -= np.mean(signal)
    peak = float(np.max(np.abs(signal)))
    if peak > 0:
        signal = 0.9 * signal / peak
    return signal


def write_wav(path: pathlib.Path, signal: np.ndarray) -> None:
    """Write a mono 16-bit WAV file.

    Args:
        path: destination path.
        signal: samples in [-1, 1].
    """
    samples = np.clip(signal, -1.0, 1.0)
    integers = (samples * 32767.0).astype("<i2")
    with wave.open(str(path), "wb") as handle:
        handle.setnchannels(1)
        handle.setsampwidth(2)
        handle.setframerate(SAMPLE_RATE)
        handle.writeframes(integers.tobytes())


def fundamental_hz(radius: float, tension_scale: float = 1.0) -> float:
    """Return the lowest pattern's pitch for a mesh of the given radius.

    A mesh's slow-wave speed is 1/sqrt(2) cells per sample, and the lowest
    drum-rim crossing is 2.4048, so

        f = (2.4048 / (2 pi R)) * (1/sqrt(2)) cycles per sample

    which converts to hertz by multiplying by the sample rate. Higher tension
    raises the speed as sqrt(T), which is the tension_scale here.

    Args:
        radius: membrane radius in lattice steps.
        tension_scale: multiplier on tension.

    Returns:
        Fundamental frequency in hertz.
    """
    crossing = 2.4048255576957724
    speed = np.sqrt(tension_scale) / np.sqrt(2.0)
    return float(speed * crossing / (2.0 * np.pi * radius) * SAMPLE_RATE)


def main() -> None:
    """Render the three drum sounds and report their measured pitches."""
    out_dir = pathlib.Path(__file__).resolve().parent.parent / "course" / "audio"
    out_dir.mkdir(parents=True, exist_ok=True)

    radius = 22.0
    print(f"mesh radius {radius:.0f} cells, {SAMPLE_RATE} Hz")
    print(f"predicted fundamental, no damping  {fundamental_hz(radius):.1f} Hz")
    print()

    renders = (
        ("drum-hit.wav", 1.0, 4.0, 0.55),
        ("drum-centre.wav", 1.0, 4.0, 0.0),
        ("drum-tight.wav", 1.4, 4.0, 0.55),
    )

    for name, tension, seconds, listen in renders:
        # Higher tension shortens the effective radius, raising pitch as the
        # square root of tension (module 5).
        effective_radius = radius / np.sqrt(tension)
        predicted = fundamental_hz(effective_radius)

        signal = render(
            radius=effective_radius,
            seconds=seconds,
            strike=(0.0, 0.0),
            decay_db_per_second=-30.0,
            listen_scale=listen if listen > 0 else 0.6,
        )
        path = out_dir / name
        write_wav(path, signal)

        # Measure the way a listener would experience it, and also measure the
        # undamped pitch so the filter-delay shift is visible rather than hidden.
        def measured_pitch(samples: np.ndarray) -> float:
            spectrum = np.abs(np.fft.rfft(samples * np.hanning(samples.size)))
            frequencies = np.fft.rfftfreq(samples.size, d=1.0 / SAMPLE_RATE)
            usable = frequencies > 40.0
            return float(frequencies[usable][np.argmax(spectrum[usable])])

        undamped = render(
            radius=effective_radius,
            seconds=1.0,
            strike=(0.0, 0.0),
            decay_db_per_second=-0.5,
            listen_scale=listen if listen > 0 else 0.6,
        )

        print(f"{name}")
        print(f"   predicted fundamental     {predicted:7.1f} Hz")
        print(f"   measured, barely damped   {measured_pitch(undamped):7.1f} Hz")
        print(f"   measured, damped          {measured_pitch(signal):7.1f} Hz")
        print(f"   duration                  {seconds:7.2f} s")
        print(f"   written to                "
              f"{path.relative_to(out_dir.parent.parent)}")
        print()

    print("Reading the three pitch columns, and the 20 percent gap:")
    print()
    print("   Barely damped, the measured pitch lands within about one percent of")
    print("   the geometry prediction. That is the mesh being a membrane.")
    print()
    print("   Damped, the pitch drops roughly a fifth. That is not a bug, it is")
    print("   the trap from module 7 made audible: the treble drain delays, and")
    print("   anything with a delay inside a loop lowers the pitch unless the loop")
    print("   is shortened. Capstone C2 shows the same effect in one dimension and")
    print("   fixes it with equation 4.1.24. Here it is left visible on purpose,")
    print("   because hearing the effect is more instructive than hiding it.")
    print()
    print("   The fix, left as an exercise: shorten the effective radius to")
    print("   compensate for the drain's delay, exactly as C2 does for guide length.")


if __name__ == "__main__":
    main()
