"""Produce the course's figures.

Writes PNG files into ``course/figures/``. Every figure is generated from the same
mathematics the modules derive, so a figure that looks wrong is a bug worth fixing
rather than a disagreement between artwork and text.

Run from the project root:

    python labs/make_figures.py
"""

import pathlib

import matplotlib

matplotlib.use("Agg")  # headless rendering, no window needed

import matplotlib.pyplot as plt  # noqa: E402
import numpy as np  # noqa: E402
from scipy.special import jv, jn_zeros  # noqa: E402

FIGURES = pathlib.Path(__file__).resolve().parent.parent / "course" / "figures"

# A restrained palette so the figures read as one set.
INK = "#1a1a1a"
MUTED = "#6b6b6b"
ACCENT = "#b3401f"
COOL = "#2c5f7c"
FILL = "#e8e2d8"


def style() -> None:
    """Apply a consistent, print-friendly style."""
    plt.rcParams.update(
        {
            "figure.dpi": 150,
            "savefig.dpi": 150,
            "font.size": 9,
            "axes.edgecolor": MUTED,
            "axes.labelcolor": INK,
            "axes.titlesize": 10,
            "axes.grid": True,
            "grid.color": "#dddddd",
            "grid.linewidth": 0.6,
            "text.color": INK,
            "xtick.color": MUTED,
            "ytick.color": MUTED,
            "legend.frameon": False,
        }
    )


def figure_sampling() -> None:
    """Show that a fast tone and a slow tone can produce identical samples."""
    sample_rate = 1000.0
    count = 26
    index = np.arange(count)

    fast = np.cos(2.0 * np.pi * 900.0 * index / sample_rate)
    slow = np.cos(2.0 * np.pi * 100.0 * index / sample_rate)

    fine = np.linspace(0.0, count - 1.0, 1200)
    fast_curve = np.cos(2.0 * np.pi * 900.0 * fine / sample_rate)
    slow_curve = np.cos(2.0 * np.pi * 100.0 * fine / sample_rate)

    fig, axes = plt.subplots(1, 2, figsize=(9.0, 3.0))

    axes[0].plot(fine, fast_curve, color=COOL, linewidth=0.9, alpha=0.35,
                 label="true 900 Hz, continuous")
    axes[0].plot(fine, slow_curve, color=ACCENT, linewidth=1.2, alpha=0.5,
                 label="true 100 Hz, continuous")
    axes[0].plot(index, fast, "o", color=INK, markersize=4.5,
                 label="samples (identical for both)")
    axes[0].set_title("Two different tones, one set of samples")
    axes[0].set_xlabel("sample number")
    axes[0].set_ylabel("value")
    axes[0].legend(fontsize=7, loc="lower left")
    axes[0].set_ylim(-1.35, 1.35)

    residual = np.abs(fast - slow)
    axes[1].semilogy(index, np.maximum(residual, 1e-17), "o-", color=ACCENT,
                     linewidth=1.0, markersize=3.5)
    axes[1].set_title("Difference between the two sample lists")
    axes[1].set_xlabel("sample number")
    axes[1].set_ylabel("absolute difference")
    axes[1].set_ylim(1e-18, 1e-13)
    axes[1].annotate("machine rounding only", xy=(12, 4e-16), fontsize=8,
                     color=MUTED, ha="center")

    fig.tight_layout()
    fig.savefig(FIGURES / "m1-impostor.png")
    plt.close(fig)


def figure_arrow() -> None:
    """Show the spinning arrow of M2: amplitude and phase as one object."""
    fig, axes = plt.subplots(1, 2, figsize=(8.0, 3.4))

    circle = plt.Circle((0, 0), 1.0, fill=False, color=MUTED, linewidth=0.8)
    axes[0].add_patch(circle)
    axes[0].axhline(0, color=MUTED, linewidth=0.6)
    axes[0].axvline(0, color=MUTED, linewidth=0.6)

    theta = np.linspace(0.0, 2.0 * np.pi, 400)
    axes[0].plot(np.cos(theta), np.sin(theta), color=FILL, linewidth=8, zorder=0)

    for angle, label, colour in (
        (0.0, r"$0$", MUTED),
        (np.pi / 4.0, r"$\pi/4$", COOL),
        (np.pi / 2.0, r"$\pi/2$", ACCENT),
        (np.pi, r"$\pi$", MUTED),
    ):
        axes[0].annotate(
            "",
            xy=(np.cos(angle), np.sin(angle)),
            xytext=(0, 0),
            arrowprops=dict(arrowstyle="-|>", color=colour, linewidth=1.6),
        )
        axes[0].text(
            1.18 * np.cos(angle), 1.18 * np.sin(angle), label, fontsize=9, color=colour
        )

    axes[0].set_xlim(-1.45, 1.45)
    axes[0].set_ylim(-1.45, 1.45)
    axes[0].set_aspect("equal")
    axes[0].set_title(r"The arrow $e^{j\theta}$ has length one")
    axes[0].set_xlabel("real part")
    axes[0].set_ylabel("imaginary part")

    t = np.linspace(0.0, 0.02, 800)
    frequency = 220.0
    axes[1].plot(t * 1000.0, np.cos(2.0 * np.pi * frequency * t), color=COOL,
                 linewidth=1.3, label="real part = the sound")
    axes[1].plot(t * 1000.0, np.sin(2.0 * np.pi * frequency * t), color=ACCENT,
                 linewidth=1.0, linestyle="--", label="imaginary part (unheard)")
    axes[1].set_title("Its two shadows: a cosine and a sine")
    axes[1].set_xlabel("time (ms)")
    axes[1].set_ylabel("value")
    axes[1].legend(fontsize=7, loc="upper right")
    axes[1].set_xlim(0, 20)

    fig.tight_layout()
    fig.savefig(FIGURES / "m2-arrows.png")
    plt.close(fig)


def figure_travelling_waves() -> None:
    """Show d'Alembert's two shapes, and their sum."""
    x = np.linspace(-3.0, 3.0, 1200)
    speed = 1.0

    def shape(u: np.ndarray) -> np.ndarray:
        return np.exp(-u * u) * np.sin(6.0 * u)

    times = (0.0, 0.35, 0.7)
    fig, axes = plt.subplots(len(times), 1, figsize=(7.2, 5.4), sharex=True)

    for axis, time in zip(axes, times):
        right = shape(x - speed * time)
        left = shape(x + speed * time)
        axis.plot(x, right, color=COOL, linewidth=1.2, alpha=0.85,
                  label="right-going")
        axis.plot(x, left, color=ACCENT, linewidth=1.2, alpha=0.85,
                  label="left-going")
        axis.plot(x, right + left, color=INK, linewidth=1.8, label="actual motion")
        axis.axhline(0, color=MUTED, linewidth=0.5)
        axis.set_ylabel(f"t = {time:g}")
        axis.set_ylim(-2.0, 2.0)

    axes[0].legend(fontsize=7, ncol=3, loc="upper center")
    axes[-1].set_xlabel("position along the string")
    axes[0].set_title("Any motion is two shapes sliding past each other")
    fig.tight_layout()
    fig.savefig(FIGURES / "m5-two-shapes.png")
    plt.close(fig)


def figure_patterns() -> None:
    """Show four membrane patterns, with their still lines and still rings."""
    radius = 1.0
    grid = np.linspace(-radius, radius, 260)
    xx, yy = np.meshgrid(grid, grid)
    rr = np.hypot(xx, yy)
    angle = np.arctan2(yy, xx)
    outside = rr > radius

    cases = [(0, 1), (1, 1), (2, 1), (0, 2)]
    fig, axes = plt.subplots(1, 4, figsize=(10.5, 2.9))

    for axis, (order, root_index) in zip(axes, cases):
        root = jn_zeros(order, root_index)[root_index - 1]
        pattern = jv(order, root * rr / radius) * np.cos(order * angle)
        pattern = np.where(outside, np.nan, pattern)

        limit = np.nanmax(np.abs(pattern))
        image = axis.imshow(
            pattern,
            extent=(-radius, radius, -radius, radius),
            origin="lower",
            cmap="RdBu_r",
            vmin=-limit,
            vmax=limit,
        )
        rim = plt.Circle((0, 0), radius, fill=False, color=INK, linewidth=1.0)
        axis.add_patch(rim)
        axis.set_title(f"pattern ({order},{root_index})", fontsize=9)
        axis.set_xticks([])
        axis.set_yticks([])
        axis.set_aspect("equal")
        axis.grid(False)

    fig.colorbar(image, ax=axes, shrink=0.75, label="displacement")
    fig.suptitle("Four patterns of a clamped circular membrane", y=1.02, fontsize=10)
    fig.savefig(FIGURES / "m6-patterns.png", bbox_inches="tight")
    plt.close(fig)


def figure_drum_rim_waviness() -> None:
    """Show the drum-rim waviness and where it crosses zero."""
    u = np.linspace(0.0, 16.0, 900)
    fig, axes = plt.subplots(1, 2, figsize=(9.0, 3.2))

    for order, colour in ((0, COOL), (1, ACCENT), (2, "#6a8a3a")):
        axes[0].plot(u, jv(order, u), color=colour, linewidth=1.3,
                     label=f"order {order}")
        crossings = jn_zeros(order, 4)
        axes[0].plot(crossings, np.zeros_like(crossings), "o", color=colour,
                     markersize=4)

    axes[0].axhline(0, color=INK, linewidth=0.7)
    axes[0].set_title("Drum-rim waviness and its crossings")
    axes[0].set_xlabel("distance outward from the centre (in crossing units)")
    axes[0].set_ylabel("displacement shape")
    axes[0].legend(fontsize=7)
    axes[0].set_xlim(0, 16)

    # The pitches of the first seven patterns, as a ratio ladder.
    roots = []
    for order in range(0, 9):
        for root_index in range(1, 6):
            roots.append((jn_zeros(order, root_index)[root_index - 1], order, root_index))
    roots.sort()
    chosen = roots[:7]
    values = np.array([value for value, _, _ in chosen])
    labels = [f"({order},{root_index})" for _, order, root_index in chosen]

    axes[1].barh(
        np.arange(len(values)),
        values / values[0],
        color=[COOL if i % 2 == 0 else ACCENT for i in range(len(values))],
        height=0.62,
    )
    axes[1].set_yticks(np.arange(len(values)))
    axes[1].set_yticklabels(labels, fontsize=8)
    axes[1].invert_yaxis()
    axes[1].axvline(1.0, color=INK, linewidth=0.8)
    for step in (2.0, 3.0, 4.0):
        axes[1].axvline(step, color=MUTED, linewidth=0.6, linestyle=":")
    axes[1].set_title("Pitch of each pattern, relative to the lowest", pad=26)
    axes[1].set_xlabel("pitch ratio")
    axes[1].set_xlim(0, 4.2)
    axes[1].set_ylim(7.1, -1.3)
    axes[1].annotate(
        "dotted: whole multiples (a string's pitches)",
        xy=(0.0, 1.075),
        xycoords="axes fraction",
        fontsize=7,
        color=MUTED,
        ha="left",
        va="bottom",
    )

    fig.tight_layout()
    fig.savefig(FIGURES / "m6-waviness.png")
    plt.close(fig)


def figure_filter_responses() -> None:
    """Show what the treble drain and the phase-only gate do."""
    omega = np.linspace(1e-6, np.pi, 800)

    fig, axes = plt.subplots(1, 3, figsize=(10.5, 3.0))

    for coefficient, colour in ((-0.9, COOL), (-0.5, ACCENT), (-0.2, MUTED)):
        gain = np.abs((1.0 + coefficient) / (1.0 + coefficient * np.exp(-1j * omega)))
        axes[0].plot(omega / np.pi, 20.0 * np.log10(gain), color=colour,
                     linewidth=1.3, label=f"a = {coefficient}")

    axes[0].set_title("Treble drain: gain falls with pitch")
    axes[0].set_xlabel("pitch as a fraction of the detail limit")
    axes[0].set_ylabel("gain (dB)")
    axes[0].legend(fontsize=7)
    axes[0].set_ylim(-30, 1)

    for coefficient, colour in ((-0.5, COOL), (0.0, MUTED), (0.5, ACCENT)):
        response = (coefficient + np.exp(-1j * omega)) / (
            1.0 + coefficient * np.exp(-1j * omega)
        )
        axes[1].plot(omega / np.pi, np.abs(response), color=colour, linewidth=1.3,
                     label=f"a = {coefficient}")

    axes[1].set_title("Phase-only gate: gain is always one")
    axes[1].set_xlabel("pitch as a fraction of the detail limit")
    axes[1].set_ylabel("gain")
    axes[1].set_ylim(0.95, 1.02)
    axes[1].legend(fontsize=7, loc="lower left")

    for coefficient, colour in ((-0.5, COOL), (0.0, MUTED), (0.5, ACCENT)):
        response = (coefficient + np.exp(-1j * omega)) / (
            1.0 + coefficient * np.exp(-1j * omega)
        )
        delay = -np.angle(response) / omega
        axes[2].plot(omega / np.pi, delay, color=colour, linewidth=1.3,
                     label=f"a = {coefficient}")

    axes[2].set_title("Gate delay: any value between 0 and infinity")
    axes[2].set_xlabel("pitch as a fraction of the detail limit")
    axes[2].set_ylabel("delay (samples)")
    axes[2].legend(fontsize=7)
    axes[2].set_ylim(0, 4)

    fig.tight_layout()
    fig.savefig(FIGURES / "m7-filters.png")
    plt.close(fig)


def figure_taper() -> None:
    """Show leakage with and without a taper, and the taper itself."""
    block = 512
    sample_rate = 1000.0
    index = np.arange(block)
    tone = np.cos(2.0 * np.pi * 100.7 * index / sample_rate)

    fig, axes = plt.subplots(1, 3, figsize=(10.5, 3.0))

    taper = np.hanning(block)
    axes[0].plot(index, taper, color=COOL, linewidth=1.3)
    axes[0].plot(index, np.ones(block), color=MUTED, linewidth=0.8, linestyle="--",
                 label="no taper")
    axes[0].set_title("The taper")
    axes[0].set_xlabel("sample in block")
    axes[0].set_ylabel("weight")
    axes[0].legend(fontsize=7)
    axes[0].set_ylim(-0.05, 1.15)

    frequencies = np.fft.rfftfreq(block, d=1.0 / sample_rate)
    for use_taper, colour, label in (
        (False, ACCENT, "no taper"),
        (True, COOL, "with taper"),
    ):
        block_data = tone * taper if use_taper else tone
        spectrum = np.abs(np.fft.rfft(block_data))
        spectrum_db = 20.0 * np.log10(np.maximum(spectrum / spectrum.max(), 1e-12))
        axes[1].plot(frequencies, spectrum_db, color=colour, linewidth=1.1,
                     label=label)

    axes[1].set_title("Ingredient list around the tone")
    axes[1].set_xlabel("frequency (Hz)")
    axes[1].set_ylabel("level relative to peak (dB)")
    axes[1].set_xlim(40, 170)
    axes[1].set_ylim(-80, 5)
    axes[1].legend(fontsize=7, loc="upper right")
    axes[1].annotate("leakage skirt", xy=(140, -45), fontsize=7, color=ACCENT)

    # A decaying tone, as an envelope over time.
    seconds = 1.6
    rate = 22050.0
    total = int(seconds * rate)
    time = np.arange(total) / rate
    envelope = 10.0 ** ((-30.0 / 20.0) * time)
    axes[2].plot(time, envelope, color=COOL, linewidth=1.4)
    axes[2].axhline(10.0 ** (-30.0 / 20.0), color=MUTED, linewidth=0.6,
                    linestyle=":")
    axes[2].annotate("−30 dB after one second", xy=(1.02, 0.032), fontsize=7,
                     color=MUTED)
    axes[2].set_title("Reading decay off a pitch-over-time picture")
    axes[2].set_xlabel("time (s)")
    axes[2].set_ylabel("amplitude")
    axes[2].set_yscale("log")
    axes[2].set_ylim(0.02, 1.2)

    fig.tight_layout()
    fig.savefig(FIGURES / "m8-taper.png")
    plt.close(fig)


def figure_mesh_isotropy() -> None:
    """Compare direction dependence of a square and a triangular mesh."""
    fig, axes = plt.subplots(1, 2, figsize=(8.4, 3.6),
                             subplot_kw={"projection": "polar"})

    angles = np.linspace(0.0, 2.0 * np.pi, 721)

    def speed(ports: int, radius: float) -> np.ndarray:
        unit_angles = 2.0 * np.pi * np.arange(ports) / ports
        total = np.zeros_like(angles)
        for unit_angle in unit_angles:
            total += np.cos(
                radius * np.cos(angles) * np.cos(unit_angle)
                + radius * np.sin(angles) * np.sin(unit_angle)
            )
        cosine = total / ports
        omega = np.arccos(np.clip(cosine, -1.0, 1.0))
        return np.where(radius > 0, omega / radius, 1.0 / np.sqrt(ports))

    for axis, ports, name in ((axes[0], 4, "square mesh (4 ports)"),
                              (axes[1], 6, "triangular mesh (6 ports)")):
        for radius, colour, label in ((0.3, COOL, "long waves"),
                                      (1.5, ACCENT, "short waves")):
            values = speed(ports, radius)
            axis.plot(angles, values, color=colour, linewidth=1.6, label=label)
        # Zoom the radial axis hard. On a full 0 to 0.7 scale a five percent
        # variation is invisible, which would defeat the figure's purpose.
        axis.set_ylim(0.62, 0.72)
        axis.set_yticks([0.64, 0.66, 0.68, 0.70, 0.72])
        axis.set_title(f"{name}\nwave speed versus direction", fontsize=9)
        axis.set_rlabel_position(112)
        axis.tick_params(labelsize=7)

    handles, labels = axes[0].get_legend_handles_labels()
    fig.legend(
        handles,
        labels,
        fontsize=8,
        ncol=2,
        loc="lower center",
        bbox_to_anchor=(0.5, -0.02),
    )
    fig.suptitle(
        "Radial axis is zoomed: a circle means the same speed in every direction",
        fontsize=9,
        color=MUTED,
        y=0.995,
    )
    fig.tight_layout(rect=(0.0, 0.06, 1.0, 0.93))
    fig.savefig(FIGURES / "m11-isotropy.png")
    plt.close(fig)


def figure_dispersion_curve() -> None:
    """Show speed falling with wavenumber, for both meshes."""
    radius = np.linspace(1e-4, np.pi, 600)
    fig, axis = plt.subplots(figsize=(6.4, 3.4))

    for ports, colour, label in ((4, ACCENT, "square mesh"), (6, COOL, "triangular mesh")):
        unit_angles = 2.0 * np.pi * np.arange(ports) / ports
        total = np.zeros_like(radius)
        for unit_angle in unit_angles:
            total += np.cos(radius * np.cos(unit_angle))
        cosine = total / ports
        usable = (cosine >= -1.0) & (cosine <= 1.0)
        omega = np.arccos(np.clip(cosine, -1.0, 1.0))
        measured = np.full_like(radius, np.nan)
        measured[usable] = omega[usable] / radius[usable]
        axis.plot(radius, measured, color=colour, linewidth=1.5, label=label)

    axis.axhline(1.0 / np.sqrt(2.0), color=MUTED, linewidth=0.8, linestyle=":",
                 label=r"ideal $1/\sqrt{2}$")
    axis.set_title("Pitch-dependent speed: short waves travel slower")
    axis.set_xlabel("wavenumber (cycles per cell, times 2 pi)")
    axis.set_ylabel("wave speed (cells per sample)")
    axis.set_xlim(0, np.pi)
    axis.set_ylim(0.55, 0.75)
    axis.legend(fontsize=7)

    axis.annotate(
        "toward the detail limit\nthe model runs slow",
        xy=(2.6, 0.63),
        fontsize=7,
        color=MUTED,
        ha="center",
    )

    fig.tight_layout()
    fig.savefig(FIGURES / "m11-dispersion.png")
    plt.close(fig)


def figure_decay_ordering() -> None:
    """Show that one treble drain damps high patterns far faster than low ones."""
    coefficient = -0.508338
    fundamental = 344.53
    harmonics = np.arange(1, 14)

    gains = [
        abs((1.0 + coefficient) / (1.0 + coefficient * np.exp(
            -1j * 2.0 * np.pi * h * fundamental / 22050.0
        )))
        for h in harmonics
    ]
    rates = np.array([20.0 * np.log10(g) * fundamental for g in gains])

    fig, axis = plt.subplots(figsize=(6.4, 3.4))
    axis.semilogy(harmonics, np.abs(rates), "o-", color=ACCENT, linewidth=1.4,
                  markersize=4)
    axis.axhline(30.0, color=MUTED, linewidth=0.8, linestyle=":",
                 label="target for the lowest pattern")

    axis.set_title("One filter, thirteen decay rates")
    axis.set_xlabel("pattern number")
    axis.set_ylabel("decay rate (dB per second, magnitude)")
    axis.set_yscale("log")
    axis.legend(fontsize=7)
    axis.annotate(
        "high patterns die\nhundreds of times faster",
        xy=(9, 800),
        fontsize=7,
        color=MUTED,
        ha="center",
    )

    fig.tight_layout()
    fig.savefig(FIGURES / "c2-decay-ordering.png")
    plt.close(fig)


def figure_mesh_modes() -> None:
    """Show a mesh spectrum against the predicted pattern pitches.

    This reuses the verified simulation from ``check_mesh_modes`` rather than
    reimplementing it, so the figure and the lab can never drift apart.
    """
    import sys

    sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
    import check_mesh_modes as mesh  # noqa: PLC0415 - deliberate local import

    radius = 20.0
    steps = 1400

    signal, _, _, _ = mesh.simulate(radius, steps)
    settled = signal[80:]
    spectrum = np.abs(np.fft.rfft(settled * np.hanning(settled.size)))
    frequencies = np.fft.rfftfreq(settled.size, d=1.0)
    theory = mesh.predicted_modes(radius, 7)

    fig, axis = plt.subplots(figsize=(6.8, 3.4))
    axis.plot(frequencies * 1000.0, spectrum / spectrum.max(), color=COOL,
              linewidth=1.0, label="measured mesh spectrum")

    for frequency, order, root_index, _ in theory:
        measured, strength = mesh.find_peak(spectrum, frequencies, frequency, tol=0.04)
        colour = ACCENT if strength > 0.02 else MUTED
        axis.axvline(frequency * 1000.0, color=colour, linewidth=1.0,
                     linestyle="--", alpha=0.85)
        axis.annotate(
            f"({order},{root_index})",
            xy=(frequency * 1000.0, 1.02),
            fontsize=6.5,
            color=colour,
            rotation=90,
            ha="right",
            va="bottom",
        )

    axis.set_title("Local junction rules reproduce a membrane's patterns")
    axis.set_xlabel("frequency (cycles per thousand time steps)")
    axis.set_ylabel("level relative to peak")
    axis.set_xlim(0, 48)
    axis.set_ylim(0, 1.28)
    axis.legend(fontsize=7, loc="upper right")

    fig.tight_layout()
    fig.savefig(FIGURES / "c3-mesh-spectrum.png")
    plt.close(fig)


def figure_loss_laws() -> None:
    """Show the three loss laws on the same drum partials."""
    import sys

    sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
    import check_loss_laws as losses  # noqa: PLC0415 - deliberate local import

    sample_rate = 22050.0
    crossings = np.array([2.4048, 3.8317, 5.1356, 5.5201, 6.3802, 7.0156, 7.5883])
    base = crossings / np.sqrt(2.0) / (2.0 * np.pi * 22.0) * sample_rate

    fig, axis = plt.subplots(figsize=(6.8, 3.4))
    for law, colour, label in (
        ("uniform", MUTED, "uniform loss"),
        ("first-order", COOL, "treble drain (the original)"),
        ("frequency-squared", ACCENT, "square law"),
    ):
        rates = losses.decay_rates(base, law, sample_rate, 300.0, -20.0)
        axis.plot(base, np.abs(rates), "o-", color=colour, linewidth=1.4,
                  markersize=5, label=label)

    axis.set_title("One knob, and the right shape for free")
    axis.set_xlabel("partial pitch (Hz)")
    axis.set_ylabel("decay rate (dB per second, magnitude)")
    axis.legend(fontsize=7)
    axis.annotate(
        "treble drain and square law\nare almost the same curve",
        xy=(700, 115),
        xytext=(480, 150),
        fontsize=7,
        color=MUTED,
        arrowprops=dict(arrowstyle="->", color=MUTED, linewidth=0.8),
    )

    fig.tight_layout()
    fig.savefig(FIGURES / "m14-loss-laws.png")
    plt.close(fig)


def figure_room_boundary() -> None:
    """Show the two boundary limits: clamped and anechoic."""
    import sys

    sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
    import check_room as room  # noqa: PLC0415 - deliberate local import

    width, height = 40, 30
    mesh = room.build_room(width, height)

    fig, axis = plt.subplots(figsize=(6.8, 3.4))
    for absorption, colour, label in (
        (0.0, COOL, "clamped wall (drumskin)"),
        (0.1, ACCENT, "partly absorbing wall"),
        (1.0, MUTED, "anechoic wall (dead room)"),
    ):
        signal = room.impulse_response(mesh, 6000, absorption)
        # Plot the energy per step, not a cumulative integral. A cumulative
        # integral can only grow, so it would be the wrong quantity to show a
        # decay with: it would make an anechoic room look like a ringing one.
        energy = signal**2
        # Smooth in dB with a running mean so the curve is readable.
        window = 40
        smoothed = np.convolve(energy, np.ones(window) / window, mode="same")
        peak = float(np.max(smoothed))
        if peak <= 0.0:
            continue
        level = 10.0 * np.log10(np.maximum(smoothed / peak, 1e-14))
        axis.plot(np.arange(signal.size), level, color=colour, linewidth=1.2,
                  label=label)

    axis.set_title("One junction rule, two acoustics")
    axis.set_xlabel("time step")
    axis.set_ylabel("energy per step (dB)")
    axis.set_ylim(-120, 5)
    axis.set_xlim(0, 6000)
    axis.legend(fontsize=7, loc="lower left")
    axis.annotate(
        "a wave leaves and never returns",
        xy=(2900, -68),
        xytext=(3300, -34),
        fontsize=7,
        color=MUTED,
        arrowprops=dict(arrowstyle="->", color=MUTED, linewidth=0.8),
    )

    fig.tight_layout()
    fig.savefig(FIGURES / "m15-rooms.png")
    plt.close(fig)


def main() -> None:
    """Generate every figure."""
    FIGURES.mkdir(parents=True, exist_ok=True)
    style()
    builders = (
        figure_sampling,
        figure_arrow,
        figure_travelling_waves,
        figure_patterns,
        figure_drum_rim_waviness,
        figure_filter_responses,
        figure_taper,
        figure_mesh_isotropy,
        figure_dispersion_curve,
        figure_decay_ordering,
        figure_mesh_modes,
        figure_loss_laws,
        figure_room_boundary,
    )
    for builder in builders:
        builder()
        print(f"wrote {builder.__name__}")
    print(f"\nfigures in {FIGURES}")


if __name__ == "__main__":
    main()