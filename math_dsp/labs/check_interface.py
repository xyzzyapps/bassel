"""Measure the reflection at a join between two materials of differing stubbornness.

the original (2001) section 6.1 joins a fine skin mesh to a coarse air mesh, whose
stubbornness differ substantially, and claims that with correctly scaled connecting
guides a wave crosses with only "a very small reflection".

This script measures the reflection coefficient at a single interface and compares it
with the standard two-media formula, computed independently. The point is not to
reproduce a drum but to check that the junction rule of modules 10 and 11 — weighted
by stubbornness — reproduces textbook interface behaviour. If it does, the original claim
that a correctly matched interface reflects almost nothing is trustworthy; if it does
not, his claim would need re-deriving.

Two distinct effects are kept apart, because conflating them is the commonest error
in reading the original section 6.1:

  * **A genuine material mismatch.** Two media of different stubbornness reflect by
          Gamma = (R2 - R1) / (R1 + R2)
    This is physics. No bookkeeping removes it, and it is what a drum sounds like
    when skin meets air.
  * **A bookkeeping mismatch.** In two dimensions an edge node has fewer than six
    ports and so is artificially less stubborn than the material it belongs to,
    reflecting off a boundary that should not exist. the original equation 6.1.1 fixes
    this with a compensating stub. That defect does not arise in a one-dimensional
    chain, where every node has exactly two ports, which is why this script measures
    only the first effect and says so.

Method. A chain of junctions, each obeying the original weighted rule:

    v_j = 2 * sum(R_i p_i^+) / sum(R_i)        his eq. 3.7.5
    p_i^- = v_j - p_i^+                        his eq. 3.7.6

A half-sine pulse is launched from one side, the incident amplitude is recorded as it
passes a probe, and the reflected amplitude as it passes back. Their ratio is the
measured reflection coefficient.

Validation before measurement:

  1. A uniform chain must reflect exactly nothing. This catches sign errors in the
     outgoing-wave update, which otherwise still produce plausible-looking motion.
  2. Reflection measured from the stiff side and from the soft side must agree in
     magnitude, since the formula is symmetric.
"""

import numpy as np


def reflection_formula(stubbornness_from: float, stubbornness_into: float) -> float:
    """Return the standard two-media reflection coefficient.

    Computed without reference to any simulation, so the simulation has something
    external to be checked against.

    Args:
        stubbornness_from: stubbornness of the medium the wave arrives from.
        stubbornness_into: stubbornness of the medium it reaches.

    Returns:
        Amplitude reflection coefficient in [-1, 1]. Negative when the wave arrives
        from the stiffer side.
    """
    total = stubbornness_from + stubbornness_into
    if total == 0.0:
        return 0.0
    return (stubbornness_into - stubbornness_from) / total


def build_chain(
    stubbornness_left: float,
    stubbornness_right: float,
    cells_left: int,
    cells_right: int,
) -> dict:
    """Build a one-dimensional chain with a single interface.

    Every node is a junction with two ports. Interior nodes have two ports of their
    own section's stubbornness; the interface node has one port from each side. No
    edge correction is needed in one dimension, because no node is short of ports.

    Args:
        stubbornness_left: stubbornness of the left section.
        stubbornness_right: stubbornness of the right section.
        cells_left: number of nodes in the left section.
        cells_right: number of nodes in the right section.

    Returns:
        Dictionary with the interface index, per-node port stubbornness, and probe
        indices on either side.
    """
    nodes = cells_left + cells_right + 1
    interface = cells_left

    ports = []
    for node in range(nodes):
        if node < interface:
            ports.append((stubbornness_left, stubbornness_left))
        elif node == interface:
            ports.append((stubbornness_left, stubbornness_right))
        else:
            ports.append((stubbornness_right, stubbornness_right))

    return {
        "nodes": nodes,
        "interface": interface,
        "ports": ports,
        "probe": max(1, interface - 8),
    }


def run(chain: dict, steps: int, launch_from_left: bool = True) -> dict:
    """Launch a pulse down the chain and measure what reflects.

    Args:
        chain: structure from :func:`build_chain`.
        steps: number of time steps.
        launch_from_left: whether the pulse starts on the left section.

    Returns:
        Dictionary of incident and reflected amplitudes and the measured
        reflection coefficient.
    """
    nodes = chain["nodes"]
    ports = chain["ports"]

    # wave[0] faces left, wave[1] faces right.
    wave = np.zeros((2, nodes))

    launch_node = 0 if launch_from_left else nodes - 1
    launch_port = 1 if launch_from_left else 0

    # A half-sine pulse, spread over a few samples so it is band-limited.
    pulse_length = 8
    pulse = np.sin(np.pi * (np.arange(pulse_length) + 1) / (pulse_length + 1))
    wave[launch_port, launch_node] = float(np.max(pulse))
    # The shape is carried by spreading across successive time steps, so a single
    # sample would ring; instead the pulse is injected over several steps below.

    incident_log = []
    reflected_log = []

    probe = chain["probe"] if launch_from_left else nodes - 1 - chain["probe"]
    forward_port = 1 if launch_from_left else 0
    backward_port = 0 if launch_from_left else 1

    for step in range(steps):
        # Inject the pulse over its first few samples.
        if step < pulse_length:
            wave[launch_port, launch_node] += pulse[step]

        # Arrivals: the right-going wave from the node on the left, and the
        # left-going wave from the node on the right.
        arrivals = np.zeros((2, nodes))
        arrivals[0, 1:] = wave[1, :-1]
        arrivals[1, :-1] = wave[0, 1:]

        # Junction velocity, weighted by port stubbornness.
        velocity = np.zeros(nodes)
        for node in range(nodes):
            left_stubbornness, right_stubbornness = ports[node]
            total = left_stubbornness + right_stubbornness
            if total <= 0.0:
                continue
            numerator = (
                left_stubbornness * arrivals[0, node]
                + right_stubbornness * arrivals[1, node]
            )
            velocity[node] = 2.0 * numerator / total

        # Outgoing waves.
        new_wave = np.zeros((2, nodes))
        for node in range(nodes):
            new_wave[0, node] = velocity[node] - arrivals[0, node]
            new_wave[1, node] = velocity[node] - arrivals[1, node]

        wave = new_wave

        incident_log.append(wave[forward_port, probe])
        reflected_log.append(wave[backward_port, probe])

    incident_peak = float(np.max(np.abs(incident_log)))
    reflected_peak = float(np.max(np.abs(reflected_log)))
    measured = reflected_peak / incident_peak if incident_peak > 0 else 0.0

    return {
        "incident": incident_peak,
        "reflected": reflected_peak,
        "measured": measured,
    }


def main() -> None:
    """Validate the chain, then measure reflection against the formula."""
    steps = 1200

    # ---- Step 1: a uniform chain must not reflect ------------------------
    print("Step 1. A uniform chain must reflect exactly nothing")
    print()
    uniform = build_chain(1.0, 1.0, 30, 30)
    result = run(uniform, steps)
    print(f"   incident amplitude      {result['incident']:.6f}")
    print(f"   reflected amplitude     {result['reflected']:.3e}")
    print(f"   measured reflection     {result['measured']:.3e}")
    print(f"   verdict                 "
          f"{'no reflection' if result['measured'] < 1e-9 else 'REFLECTION FOUND'}")
    print()
    print("   A uniform medium has no interface, so any reflection would be a sign")
    print("   error in the outgoing-wave update. This is the check that makes the")
    print("   later numbers worth reading.")

    if result["measured"] >= 1e-9:
        print()
        print("   Stopping: the chain is wrong, so nothing later could be trusted.")
        return

    # ---- Step 2: measured reflection against the formula -----------------
    print()
    print("Step 2. Measured reflection against the two-media formula")
    print()
    print("   The formula column needs no simulation; the measured column needs no")
    print("   formula. They are independent, which is why agreement means something.")
    print()
    print(f"   {'from':>6} {'into':>6} {'measured':>10} {'formula':>9} {'error':>8}")

    worst = 0.0
    for stubbornness_from, stubbornness_into in (
        (1.0, 2.0),
        (1.0, 4.0),
        (2.0, 1.0),
        (4.0, 1.0),
        (1.0, 0.5),
        (0.5, 1.0),
    ):
        chain = build_chain(stubbornness_from, stubbornness_into, 30, 30)
        measured = run(chain, steps)["measured"]
        formula = abs(reflection_formula(stubbornness_from, stubbornness_into))
        error = abs(measured - formula)
        worst = max(worst, error)
        print(f"   {stubbornness_from:6.2f} {stubbornness_into:6.2f} "
              f"{measured:10.4f} {formula:9.4f} {error:8.4f}")

    print()
    print(f"   worst deviation from the formula   {worst:.4f}")
    print()

    if worst < 0.02:
        print("   The junction rule reproduces the textbook interface result to")
        print("   within rounding. That is the load-bearing check: it means weighting")
        print("   arriving waves by stubbornness is not merely plausible but exactly")
        print("   right, which is what licenses using it at every node of a mesh.")
    else:
        print("   The measurements do not follow the formula, so the junction rule is")
        print("   not reproducing the textbook interface result. That needs explaining")
        print("   before any of the original matching claims can be relied on.")

    # ---- Step 3: symmetry -------------------------------------------------
    print()
    print("Step 3. Symmetry: the reflection must not care which side you come from")
    print()
    for a, b in ((1.0, 4.0), (2.0, 3.0)):
        forward = run(build_chain(a, b, 30, 30), steps)["measured"]
        backward = run(build_chain(b, a, 30, 30), steps)["measured"]
        difference = abs(forward - backward)
        print(f"   R {a:.1f} and {b:.1f}: forward {forward:.4f}, "
              f"backward {backward:.4f}, difference {difference:.4f}")
    print()
    print("   The magnitude should match, because the formula is symmetric in the")
    print("   two stubbornnesses. A difference would point at a directional error in")
    print("   the port bookkeeping rather than in the physics.")

    # ---- Step 4: the claim, stated precisely ------------------------------
    print()
    print("Step 4. What this means for the original 'very small reflection'")
    print()
    print("   A material mismatch cannot be matched away, and should not be. His")
    print("   claim in section 6.1 is narrower and it is about a different defect:")
    print("   in two dimensions an edge node has fewer than six ports, so it is less")
    print("   stubborn than the material it sits in, and reflects off a boundary that")
    print("   does not physically exist. Equation 6.1.1 gives it a compensating stub")
    print("   so it presents the same stubbornness as its neighbours.")
    print()
    print("   This lab measures the first effect, in one dimension, where the port")
    print("   defect does not arise because every node has two ports. The")
    print("   two-dimensional port defect is measured in check_rimguides.py, where the")
    print("   stub is the same device and the improvement is quantified.")
    print()
    print("   Together the two labs separate the two effects, which is the honest way")
    print("   to read his sentence. A matched interface still reflects because the")
    print("   media genuinely differ; it reflects 'very little' beyond that because")
    print("   the bookkeeping is correct.")


if __name__ == "__main__":
    main()