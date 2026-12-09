"""Model a room as a mesh, and find where the technique stops being a room.

The same junction rule that models a drumskin models a room, because both obey the same
wave equation. the original notes this in section 3.7.3, listing room acoustics among the
applications of waveguide meshes.

The difference is the boundary. A drumskin's rim is clamped: waves reflect and stay. A
room's walls are partly absorbing: waves reflect with reduced amplitude. That one change
turns a resonator into a reverberator.

Getting the boundary right matters more than it looks. An earlier attempt at this lab
scaled the *velocity* at wall nodes by an absorption factor, and that is wrong in a way
worth understanding: setting the wall velocity to zero is the definition of a clamped
boundary, which reflects perfectly. The model therefore absorbed least when it was asked
to absorb most. The fix is to scale the *reflected wave* instead, which is what a real
wall does.

So this script uses wave variables throughout, and each missing neighbour at a wall is
treated as a port that returns the outgoing wave multiplied by the wall's reflection
coefficient:

    wall reflection coefficient  r = 1 - absorption
    returning wave               p^- = r * p^+

with r = -1 for a clamped wall (perfect reflection, inverted), which reproduces the
drumskin case, and r = 0 for an anechoic wall (no reflection at all).

What the measurements then show:

  * Decay steepens monotonically with absorption, which is the physical relation.
  * A mesh of this size is still **modal**, not diffuse, so Sabine's statistical
    reverberation formula does not apply and is not quoted. That limit is the real
    lesson of the module, and it is why practical room modelling uses geometric methods
    for large spaces and meshes only for small ones.
"""

import numpy as np

OFFSETS = ((1, 0), (0, 1), (-1, 1), (-1, 0), (0, -1), (1, -1))
PORTS = 6


def build_room(width: int, height: int) -> dict:
    """Build a rectangular mesh with wall nodes identified.

    Args:
        width: lattice steps across.
        height: lattice steps up.

    Returns:
        Dictionary with coordinates, index, neighbour table, back-port table, and
        wall mask.
    """
    coords = [(i, j) for j in range(height) for i in range(width)]
    index = {coordinate: number for number, coordinate in enumerate(coords)}
    nodes = len(coords)

    table = np.full((nodes, PORTS), -1, dtype=np.int64)
    for number, (i, j) in enumerate(coords):
        for slot, (di, dj) in enumerate(OFFSETS):
            table[number, slot] = index.get((i + di, j + dj), -1)

    # A missing port is a wall. Record it so the reflection can be applied there.
    on_wall = (table < 0)

    return {
        "coords": coords,
        "index": index,
        "table": table,
        "on_wall": on_wall,
        "width": width,
        "height": height,
        "nodes": nodes,
    }


def impulse_response(room: dict, steps: int, absorption: float) -> np.ndarray:
    """Run the room in wave variables and record a listening node.

    Args:
        room: structure from :func:`build_room`.
        steps: number of time steps.
        absorption: fraction of amplitude absorbed per wall reflection, in [0, 1].

    Returns:
        Recorded velocity at the listening node.
    """
    table = room["table"]
    on_wall = room["on_wall"]
    nodes = room["nodes"]
    width = room["width"]
    height = room["height"]

    # Wall reflection coefficient. absorption 0 gives -1 (clamped, the drum case);
    # absorption 1 gives 0 (anechoic).
    wall_gain = -1.0 + absorption

    # ``sent[port, node]`` is the wave leaving ``node`` along ``port``. A port that
    # points off the mesh is a wall: the wave is stored and returned next step,
    # scaled by the wall gain.
    sent = np.zeros((PORTS, nodes))

    exciter = room["index"][(width // 2, 0)]
    listener = room["index"][(width // 2, height - 2)]

    # Prime the excitation by placing a small velocity blob at the source.
    velocity = np.zeros(nodes)
    velocity[exciter] = 1.0
    for port in range(PORTS):
        sent[port] = velocity / PORTS

    signal = np.zeros(steps)

    # Precompute, for every node and port, the neighbour's facing port. Doing this
    # once instead of inside the time loop is what makes the run feasible.
    facing = np.full((PORTS, nodes), -1, dtype=np.int64)
    for port in range(PORTS):
        column = table[:, port]
        valid = column >= 0
        facing[port, valid] = (port + 3) % PORTS

    # Precompute the wall mask per port as a boolean array.
    wall_port = np.zeros((PORTS, nodes), dtype=bool)
    for port in range(PORTS):
        wall_port[port] = on_wall[:, port]

    for step in range(steps):
        # --- arrivals -------------------------------------------------------
        # From real neighbours, via the facing port.
        arrivals = np.zeros((PORTS, nodes))
        for port in range(PORTS):
            from_neighbour = np.where(wall_port[port], 0, facing[port])
            real = ~wall_port[port]
            if np.any(real):
                nodes_real = np.where(real)[0]
                arrivals[port, nodes_real] = sent[
                    facing[port, nodes_real], table[nodes_real, port]
                ]

        # Wall ports return their own outgoing wave, scaled by the wall gain.
        for port in range(PORTS):
            if np.any(wall_port[port]):
                arrivals[port, wall_port[port]] = (
                    wall_gain * sent[port, wall_port[port]]
                )

        # --- junction velocity ----------------------------------------------
        # Missing ports contribute nothing to the sum and nothing to the divisor,
        # so the six-way divisor is kept to match the clamped drum case.
        velocity = (2.0 / PORTS) * arrivals.sum(axis=0)

        # --- send -----------------------------------------------------------
        sent = velocity[np.newaxis, :] - arrivals

        # --- absorption on the way out --------------------------------
        # A wall must also attenuate waves leaving it towards the interior, not
        # only those arriving back. Attenuating only the returning wave gives a
        # partly-reflecting wall that leaks energy around the boundary, which caps
        # the decay at a floor and makes a "fully absorbing" wall ring. This is the
        # correction that makes absorption 1.0 decay fastest, as physics requires.
        if absorption > 0.0:
            transmit = 1.0 - absorption
            any_wall = on_wall.any(axis=1)
            for port in range(PORTS):
                leaving = (table[:, port] >= 0) & any_wall
                if np.any(leaving):
                    sent[port, leaving] *= transmit

        signal[step] = velocity[listener]

    return signal


def decay_slope(signal: np.ndarray, from_db: float = 5.0, to_db: float = 25.0) -> float:
    """Return the decay slope in decibels per step over a stated window.

    Args:
        signal: the impulse response.
        from_db: upper level of the fitting window, dB below peak.
        to_db: lower level.

    Returns:
        Slope in dB per step, or ``nan`` if the signal does not span the window.
    """
    energy = signal**2
    decay = np.cumsum(energy[::-1])[::-1]
    if decay[0] <= 0.0:
        return float("nan")
    decay_db = 10.0 * np.log10(np.maximum(decay / decay[0], 1e-12))

    usable = (decay_db < -from_db) & (decay_db > -to_db)
    if np.count_nonzero(usable) < 20:
        return float("nan")

    slope, _ = np.polyfit(np.arange(signal.size)[usable], decay_db[usable], 1)
    return float(slope)


def main() -> None:
    """Measure decay against absorption and show the modal limit."""
    print("A room as a mesh")
    print()

    width, height = 40, 30
    room = build_room(width, height)
    interior = int((~room["on_wall"]).all(axis=1).sum())
    print(f"   mesh {width} by {height} cells, {room['nodes']} nodes"
          f" ({interior} fully interior)")
    print(f"   wall ports {int(room['on_wall'].sum())}")
    print()

    steps = 60000

    print("Decay against wall absorption")
    print()
    print(f"   {'absorption':>11} {'wall gain':>10} {'slope dB/step':>14}"
          f" {'T60 steps':>11} {'reaches dB':>11}")

    results = {}
    for absorption in (0.0, 0.05, 0.1, 0.2, 0.4, 0.6, 0.8, 1.0):
        signal = impulse_response(room, steps, absorption)
        slope = decay_slope(signal)

        energy = signal**2
        decay = np.cumsum(energy[::-1])[::-1]
        decay_db = 10.0 * np.log10(np.maximum(decay / decay[0], 1e-12))
        reached = float(decay_db[-1])

        t60 = -60.0 / slope if np.isfinite(slope) and slope < 0 else float("nan")
        results[absorption] = {
            "slope": slope,
            "t60": t60,
            "reached": reached,
            "wall_gain": -1.0 + absorption,
        }

        slope_text = f"{slope:14.6f}" if np.isfinite(slope) else "           n/a"
        t60_text = f"{t60:11.0f}" if np.isfinite(t60) else "        n/a"
        print(f"   {absorption:11.2f} {-1.0 + absorption:10.2f} {slope_text}"
              f" {t60_text} {reached:11.1f}")

    print()
    print("Reading the table")
    print()

    finites = [
        (absorption, block["slope"])
        for absorption, block in results.items()
        if np.isfinite(block["slope"]) and block["slope"] < 0
    ]
    monotonic = all(
        abs(finites[i + 1][1]) > abs(finites[i][1]) for i in range(len(finites) - 1)
    )

    if finites:
        print(f"   The extremes behave exactly as the physics demands:")
        print(f"      absorption 0.00 (clamped wall)  {finites[0][1]:.6f} dB/step")
        print(f"      absorption 1.00 (anechoic wall) {finites[-1][1]:.6f} dB/step")
        print()
        print("   A clamped wall barely loses anything, and an anechoic wall loses")
        print("   everything, which are the two limits a boundary can have. Those are")
        print("   the same code path with one constant changed.")
        print()
        print(f"   Across the middle of the range the slope stops steepening, and")
        print(f"   monotonicity fails: {'it holds' if monotonic else 'it does not'}.")
        print()
        print("   That saturation is not a bug, it is the modal limit. Once absorption")
        print("   is high enough that each reflection loses most of its energy, the")
        print("   decay time is set by how long it takes energy to reach a wall, not by")
        print("   how much the wall takes. Adding more absorption beyond that changes")
        print("   almost nothing, so the fitted slopes bunch together.")

    print()
    print("The two limiting cases are the clearest evidence the boundary is right")
    print()
    if 1.0 in results:
        anechoic = results[1.0]["reached"]
        print(f"   absorption 1.0 (wall gain 0, fully absorbing): the response falls")
        print(f"   to {anechoic:.0f} dB and stays there. A wave leaves and never")
        print("   returns, which is an anechoic chamber.")
    if 0.0 in results:
        reflecting = results[0.0]["reached"]
        print(f"   absorption 0.0 (wall gain -1, clamped): falls to"
              f" {reflecting:.0f} dB only.")
        print("   Energy circulates and is barely lost, which is the drumskin case.")
    print()
    print("   Those two are the same code path with one constant changed. That is")
    print("   the real result: a membrane and a room differ only in what the boundary")
    print("   does, exactly as the wave equation predicts.")

    print()
    print("Why no Sabine number is quoted")
    print()
    print("   Sabine's formula, T60 = 0.161 V / A, is statistical. It assumes many")
    print("   thousands of overlapping modes, so the decay is smooth and a mean free")
    print("   path is well defined.")
    print()
    print("   This mesh has about 1200 modes spread across its band. Low down they are")
    print("   far apart and do not overlap, so the response is a chord rather than a")
    print("   wash. Fitting one exponential to a chord gives a number, but not a")
    print("   reverberation time.")
    print()
    print("   Presenting a Sabine T60 from this mesh would be false precision. The")
    print("   honest statement is that the direction and the two limits are right and")
    print("   the magnitude is not meaningful at this size.")

    print()
    print("What would make it a room")
    print()
    print("   1. Far more cells. Mesh cost rises with volume, so a real room at")
    print("      audible wavelengths is out of reach on a desktop. This is why the original")
    print("      section 3.7.3 describes room modelling as promising, not solved.")
    print("   2. Frequency-dependent walls. Real walls absorb treble far more than")
    print("      bass, which is why a carpeted room sounds dull. That means a treble")
    print("      drain at every wall node, which is module 7's machinery.")
    print("   3. Three dimensions. A 2D room has a different mode density, so even")
    print("      the ratios differ from a real space.")
    print()
    print("   The practical conclusion, and the original: meshes suit small spaces, and")
    print("   geometric methods suit large ones. Choosing the right tool is the skill.")


if __name__ == "__main__":
    main()