# bassel — Software Requirements Specification

bassel is a CLAP audio plugin (instrument) that synthesises a bass drum / timpani
head by modal superposition, and renders the vibrating membrane live in 3D.

Version 0.1.0. Windows x64. C++20 on MinGW-w64 UCRT.

---

## 1. Purpose and scope

The instrument answers two questions at once:

1. **What does a drum head sound like when you model the physics instead of
   sampling it?** A circular membrane clamped at the rim has eigenmodes whose
   frequencies are ratios of Bessel zeros. Summing them with a strike-dependent
   excitation gives the characteristic inharmonic partials of a real head, and
   moving the strike point changes which partials speak.
2. **What does it look like?** The editor draws the actual superposition
   displacement field `sum a_nm * J_n(j_nm r) cos(n(phi - phi_strike))` as a
   shaded 3D surface with a diverging colormap and a wireframe, in the style of
   a MATLAB surface plot of a Bessel function.

Out of scope for 0.1.0: multiple simultaneous head models, microphone
positioning, VST3/AU wrappers, macOS/Linux builds, MIDI file playback.

---

## 2. Physics and signal model

### 2.1 The mode set

A thin circular membrane of radius `R`, clamped at `r = R`, satisfies the wave
equation with zero boundary displacement. Its normal modes are

```
u_nm(r, phi, t) = J_n(j_nm r / R) * cos(n (phi - phi_0)) * cos(omega_nm t)
```

where `J_n` is the Bessel function of the first kind of order `n`, and `j_nm` is
its `m`-th positive zero. The eigenvalue relation is `omega_nm = c j_nm / R`, so
every mode's frequency is fixed by a Bessel zero:

```
f_nm = f_01 * (j_nm / j_01)
```

The first ratios, which are the classic inharmonic drum partials:

| mode | ratio | note |
|---|---|---|
| (0,1) | 1.0000 | fundamental, axially symmetric |
| (1,1) | 1.5933 | first asymmetric mode |
| (2,1) | 2.1355 | |
| (0,2) | 2.2954 | second axially symmetric partial |
| (3,1) | 2.6531 | |

### 2.1a Loaded heads: why a tabla has a pitch and a timpani does not

Those ratios are **inharmonic**: 1.59 is not a musical interval, so an unloaded
membrane has no clear pitch. That is correct for a timpani, a bass drum or a
frame drum, and it is why they sound like drums rather than notes.

The tabla, mridangam, dholak and most other South Asian drums escape this by
gluing a heavier patch — the *syahi*, a paste of iron oxide, soot and starch —
onto the head. The patch is roughly eight times the skin's density and covers
about a quarter of the area. Raman (1934) showed that the first nine modes then
collapse into five nearly harmonic partials, which is why these drums are tuned to
the tonic and can play pitched phrases.

bassel models this directly rather than faking it. The head becomes piecewise
uniform:

- Wave speed is `c = sqrt(T/rho)`, so inside a heavier patch the wavenumber is
  **larger**: `k_in = k * sqrt(sigma)` where `sigma` is the density ratio.
- Inside (`rho < b`) the solution must be finite at the origin, so it is
  `J_n(k_in rho)`.
- Outside (`b < rho < 1`) the origin is not in the domain, so a second independent
  solution is needed; the general solution is a combination of `J_n` and `Y_n`.
- Matching displacement and slope at `rho = b`, with the rim clamped, leaves one
  equation whose roots are the mode frequencies.

Two parameters expose it: `load_radius` (patch size) and `load_density` (how much
heavier than the skin). With `load_density = 1` the model reduces exactly to the
Bessel zeros, which is asserted by the tests and is the correctness proof.

Measured behaviour of the solver, sweeping the parameters:

| loading | first five partial ratios |
|---|---|
| none | 1.000, 1.593, 2.136, 2.295, 2.653 |
| syahi = 60x, r = 0.375 | 1.000, 1.996, 3.045, 3.216, 4.069 |

The loaded column has a genuine octave at the second partial: that is the pitch.

### 2.1b Why the outer region is integrated, not evaluated

The textbook route is `Y_n` for the outer region. bassel does **not** use it. `Y_n`
has no simple closed form at integer order, and a hand-rolled series for it was
wrong twice during development with no cheap way to tell. Instead the outer
solution is obtained by integrating Bessel's equation

```
rho^2 u'' + rho u' + (k^2 rho^2 - n^2) u = 0
```

outward from the patch edge with RK4, starting from the inner `J_n` solution and
its derivative. This needs no second special function, and its unloaded limit
self-checks: with `sigma = 1` the initial condition is `J_n` at every step, so the
rim value is exactly `J_n(k)` and the roots are exactly the Bessel zeros.

Cost note: the solver is the hot path of a loading change, because the bisection
calls it ~100 times per root. 16 integration steps per wavelength brings a solve to
2.9 ms; the first version used 4000 steps per unit and took 65 ms. It runs only
when the loading parameters change, never in the audio callback.

### 2.2 Excitation

Striking the head at normalised radius `rho_s` sets each mode's initial
amplitude proportionally to its own displacement at that point:

```
a_nm ~ |J_n(j_nm rho_s)| * ratio_nm^(-(0.35 + 0.9 * damping))
```

The consequences are musically correct and are asserted in the tests:

- A **centre strike** (`rho_s = 0`) excites only `n = 0` modes, because
  `J_n(0) = 0` for `n > 0`. The head sounds like a pure deep boom.
- A **strike near the rim** excites the angular modes strongly, giving the
  brighter, more complex tone a real drum produces when struck off-centre.
- Amplitudes are normalised so the summed displacement at the instant of impact
  equals the note velocity, which makes velocity scaling predictable.

Because `cos(n(phi - phi_0))` only rotates the pattern, the strike **azimuth**
does not affect the sound at all. It is still tracked, because the renderer must
draw the lobes where the strike actually happened. Each successive strike
advances the azimuth by the golden angle so repeated hits do not produce
identical-looking patterns.

### 2.3 Synthesis

Each mode is an exponentially decaying complex phasor, advanced by one complex
multiply per sample:

```
z <- r_nm * (cos w + i sin w) * z        (r_nm = per-sample magnitude decay)
output += Re(z)
```

This is the standard coupled-form resonator. It is chosen over a biquad because
the decay and the rotation are independent, so retuning does not perturb the
envelope, and because it cannot go unstable for `r < 1`.

Decay times follow `T60_nm = decay * ratio_nm^(-2 * damping)`. At
`damping = 0` every partial rings equally long (an ideal membrane); at
`damping = 1` the third partial is about eight times shorter, which is close to
a real skin head.

Additions on top of the modal body:

- **Beater transient**: a short lowpassed-noise burst whose level is set by the
  `Beater` parameter. 30 ms T60, sample-rate independent.
- **Attack pitch bend**: the whole bank starts `Pitch Drop` semitones sharp and
  relaxes to the tuned pitch over roughly 45 ms, one-pole smoothed. This is what
  makes a timpani stroke sound struck rather than switched on. The bend is
  applied to the rotation rate only, so the phase is continuous and there is no
  click.
- **DC blocker**: one-pole highpass at ~0.995 coefficient, because the modal sum
  has a small DC component at onset.
- **Choke**: a 12 ms fade of the whole bank, applied multiplicatively so the
  phasors are untouched and a re-strike after a choke is clean.

### 2.4 Numerics

`J_n` is evaluated by three regimes, chosen because a single series does not
work across the range:

| region | method | why |
|---|---|---|
| `x < 12` | power series | almost no cancellation, converges fast |
| `x >= 12`, `n <= 1` | Hankel asymptotic, terms until smallest | accurate to ~1e-15 |
| `x >= n` (above turning point) | upward recurrence from accurate J0/J1 | the series loses ~10 digits here |
| `x < n` (below turning point) | power series | J_n is exponentially small; no cancellation |

The series alone loses ten digits at `J_8(29.5)`; the recurrence is stable
exactly where the series is not. Verified against Abramowitz & Stegun reference
values to better than 1e-11.

Zeros are found by scanning outward for a sign change and bisecting. The scan
step (0.02) is far below the oscillation period (~2*pi) so no root can be
skipped, and the search starts from McMahon's asymptotic estimate so high orders
do not scan from the origin. Sign changes are detected by comparing **sign
bits**, not by testing `fa*fb < 0`: for order 8 near the origin `J_n ~ 1e-13`,
and the product of two such values underflows to `+0`, which silently defeats
the classic test. This was a real bug during development.

---

## 3. Architecture

```
                    +---------------------------+
                    |        CLAP host          |
                    +------------+--------------+
                                 | clap_entry
                    +------------v--------------+
                    |  src/plugin/plugin.cpp    |   only TU that includes clap.h
                    |  factory, ports, params,  |
                    |  state, gui, timer        |
                    +------+-------------+------+
                           |             |
             audio thread  |             | main thread (host timer, ~60 Hz)
                           |             |
        +------------------v--+      +---v---------------------+
        |   core::Synth       |      |   gui::Gui              |
        |   24 phasor modes   |      |   window + frame loop   |
        |   no alloc, no lock |      |                         |
        +----------+----------+      +---+---------------+-----+
                   |                     |               |
                   | seqlock snapshot    |               |
                   +-------------------->|               |
                                         |               |
                          +--------------v---+   +-------v---------+
                          | MembraneRenderer |   |  UiLayout /     |
                          | mesh + colormap  |   |  widgets, keys  |
                          +------------------+   +-----------------+
```

### 3.1 Layer rules

- `src/core/` — pure computation. No OS, no GL, no CLAP, no allocation in
  realtime paths, no logging from realtime paths. Fully unit tested.
- `src/gui/` — raylib and Win32. Never includes `clap.h`.
- `src/gui/font.{hpp,cpp}` — the only text entry point. It loads the embedded
  JetBrains Mono faces and exposes `draw_text` / `measure_text`; the rest of the
  GUI never calls `DrawText` or `MeasureText` directly.
- `src/plugin/` — CLAP only. Never includes `raylib.h`.
- `tools/` — harnesses that link the same objects the plugin uses.

### 3.2 The raylib / windows.h boundary

`raylib.h` and `windows.h` **cannot coexist in one translation unit**. Both
declare `Rectangle`, `CloseWindow` and `ShowCursor`, and raylib's `DrawText`
collides with `DrawTextA`. This is not stylistic; the compiler rejects it.

The boundary is enforced by `gui/platform.hpp`, which deals only in `void *` and
plain integers. `gui/w32_host.cpp` is the **only** GUI file that includes
`windows.h`; every other GUI file includes only `raylib.h`. Verified by the
build, which would fail loudly if a header leaked across.

### 3.3 Threading

| thread | owns | rules |
|---|---|---|
| audio | `Synth` modes and parameters | never allocates, locks or logs |
| host main | `Gui`, all GL, window messages | reads snapshots, never touches the synth |
| any | log sink | mutex-protected, never called from audio |

Communication is one-way per direction and lock-free:

- **GUI → audio**: parameter edits, note events, preset bundles, choke and
  gesture begin/end go into one fixed-size SPSC ring (`Plugin::EventQueue`, 256
  slots). The producer advances `head`, the consumer advances `tail`; neither can
  erase the other's work. An earlier shared counter could lose an event pushed
  while the audio thread was draining. A full queue drops the newest entry,
  which is acceptable at control rate. The audio thread drains the ring at the
  top of `process()` and is the only thread that writes the `Synth`.
- **audio → GUI**: the display state (mode amplitudes, energy, strike azimuth) is
  published through a **seqlock**. The writer bumps an atomic sequence number to
  an odd value, writes the payload, then bumps it even; the reader retries if the
  value changed. The audio thread never waits. If the reader exhausts its retry
  budget it returns the last coherent frame rather than a blank one.
- **plugin → host**: parameter changes made in the GUI are echoed to the host as
  `CLAP_EVENT_PARAM_VALUE` (and gesture begin/end) on `process->out_events`,
  instead of a parameter rescan per frame.

The loaded-membrane solve never runs on the audio thread. When a loading
parameter changes, the plugin asks the host for a main-thread callback and runs
`Synth::solve_loading()` there (the standalone runs it from its UI loop). The
solve publishes its ratio table under a seqlock; `process()` copies the table
once per generation, which measured 0.006 ms against the 2.67 ms budget for 128
frames. The audio thread also never logs or takes the Bessel-cache mutex.

The first version of the seqlock wrote the payload *before* marking the sequence
odd, which allows a reader to observe a half-updated frame. Fixed, and the
reason is documented in `synth.cpp`.

### 3.4 One GUI per process

raylib keeps window, GL context, font, shader and batch state in **file-scope
statics**. Two instances with open editors would silently fight over them. The
GUI therefore takes a process-wide mutex and the second instance to request an
editor reports failure with one host log warning; its DSP keeps working. This is
an accepted constraint of choosing raylib (see `docs/probes.md`).

---

## 4. Parameters

Twelve parameters, all automatable and modulatable.

| id | symbol | range | default | display |
|---|---|---|---|---|
| 0 | `tune` | 30–400 Hz | 55 Hz | note name + Hz |
| 1 | `decay` | 0.05–12 s | 2.20 s | seconds, log-mapped |
| 2 | `damping` | 0–1 | 0.55 | percent |
| 3 | `beater` | 0–1 | 0.45 | percent |
| 4 | `pitch_drop` | 0–12 st | 2.0 st | semitones |
| 5 | `strike_radius` | 0–1 | 0.32 | percent |
| 6 | `stick_azimuth` | 0–360 deg | 125 deg | degrees |
| 7 | `stick_height` | 0–1 | 0.55 | percent |
| 8 | `stick_tilt` | 0–85 deg | 58 deg | degrees |
| 9 | `load_radius` | 0–0.95 | 0 | percent |
| 10 | `load_density` | 1–60 | 1 | ratio |
| 11 | `gain` | -24–+12 dB | -3.0 dB | dB |
| 12 | `wires` | 0–1 | 0 | percent |
| 13 | `head2_pitch` | -24–+24 st | -12 st | semitones |
| 14 | `coupling` | 0–1 | 0 | percent |
| 15 | `kettle` | 0–1 | 0 | percent |
| 16 | `body` | 0–1 | 0 | percent |
| 17 | `stick2_level` | 0–1 | 0 | percent |
| 18 | `stick2_radius` | 0–1 | 0.5 | percent |
| 19 | `stick2_azimuth` | 0–360 deg | 45 deg | degrees |
| 20 | `stick2_velocity` | 0–1 | 1 | percent |
| 21 | `pressure` | 0–1 | 0 | percent |
| 22 | `patch_offset` | 0–1 | 0 | percent |
| 23 | `head2_load_radius` | 0–0.95 | 0 | percent |
| 24 | `head2_load_density` | 1–60 | 1 | ratio |

`load_radius` and `load_density` are the syahi. They are the parameters that
decide *which instrument* this is; everything else shapes the stroke.

### 4.1 Presets

`core/presets.cpp` holds thirteen named instruments. The presets are physically
motivated rather than sampled, and each carries a one-line note on what its
loading does acoustically.

| preset | family | loading | character |
|---|---|---|---|
| Tabla Dayan | Indian | 60x, r=0.375 | near 1:2:3:4, sharp pitched stroke |
| Tabla Bayan | Indian | 22x, r=0.52 | deep, gliding, hand-modulated |
| Mridangam | Indian | 40x, r=0.42 | heavy shell, long sustain |
| Ghatam | Indian | 12x, r=0.22 | clay pot, bright and ringing |
| Dholak | Indian | 18x, r=0.18 | loose slappy skin, mid pitch |
| Dhol | Indian | 8x, r=0.10 | large barrel, boom and slap |
| Kanjira | Indian | none | small frame drum, very short |
| Thavil | Indian | 20x, r=0.28 | Tamil barrel drum, hard attack |
| Timpani | Western | none | long soft boom |
| Bass Drum | Western | none | deep and damped |
| Snare Drum | Western | none | very short, bright |
| Frame Drum | Folk | none | loose mid-pitch skin |
| Two-Headed Drum | Folk | none | two coupled heads a fifth apart |

A preset is a pure parameter bundle, so a user who drags any slider away from its
preset values gets a custom instrument, and the selector then highlights the
preset whose loading is closest.

### 4.2 Every mode comes from the Bessel solver

This is a hard invariant, not an implementation detail. All 24 modes of every
preset are eigenvalues of the membrane problem solved in `loading.cpp`: either the
composite (loaded) problem or, for unloaded heads, the plain Bessel zeros, which the
same solver returns as the `sigma = 1` limit. There is no sampled or hand-tuned
partial table anywhere in the instrument.

Two bugs violated this and are recorded because both were silent:

- The solver's search bound was a fixed `k_max = 14.0`, but the 24 modes span `k`
  from 2.40 to 18.98. Every loaded preset silently lost its top modes. The bound is
  now derived from the requested orders.
- The missing modes were then filled with *unloaded* Bessel ratios, which are
  smaller than the solver's, so the mode list came out of frequency order. The
  synth now refuses to mix sources: if the solver returns fewer than `kModeCount`
  modes it keeps the previous table and logs a warning, rather than shipping a
  scrambled instrument.

`test_presets` asserts, for every preset, that the mode set is complete, that the
ratios ascend, and that every loaded preset differs from the unloaded set.

---

## 5. Rendering

### 5.0 Typography

raylib draws with a built-in pixel font and offers no `SetFontDefault()`, so
`DrawText` / `MeasureText` cannot be aimed at a custom face. Every text call in
the GUI therefore goes through `gui/font.hpp`:

- `draw_text()` and `measure_text()` wrap `DrawTextEx` / `MeasureTextEx`, so
  layout and drawing always use the same metrics.
- The Regular and Bold faces of **JetBrains Mono** (SIL OFL 1.1) are compiled
  into the binary. `tools/embed_font.cmake` turns the vendored TTFs into C++
  byte arrays at build time, and `font_load()` hands them to
  `LoadFontFromMemory()`. No font file is shipped beside the plugin, which keeps
  the import table limited to Windows system DLLs.
- The atlas is rasterised at 48 px with bilinear filtering and drawn between 9
  and 18 px. A monospaced face removes the default font's proportional
  surprises; the measured width is used everywhere a label is centred.
- `font_load()` runs after `InitWindow()`; `font_unload()` runs before
  `CloseWindow()`, while the GL context is current. This is the same rule the
  membrane renderer and prop shader follow. If loading fails, the wrappers fall
  back to raylib's default font rather than leaving the UI blank.

### 5.1 Surface

A 65 x 33 vertex grid over `(rho, phi)` is evaluated per frame from the mode
amplitudes:

- **height**: `sum a_nm * J_n(j_nm rho) * cos(n(phi - phi_strike))`, normalised
  by the snapshot energy so a hard hit does not overflow the frame.
- **normals**: central differences of the height field in cylindrical
  coordinates, flipped to always point up.
- **colours**: a diverging map — deep blue (down) → cyan → white (rest) →
  pink-light → pink (up) — scaled by the frame's peak height so both lobes are
  always visible.
- **wireframe**: every 3rd radial ring and every 8th angular line in near-black,
  lifted 0.015 units to avoid z-fighting. The rim is drawn unconditionally,
  because 32 rings is not a multiple of 3 and the stepped loop would leave the
  disc's outer edge unframed.
- **axes**: a MATLAB-style open box with tick marks, matching the reference
  image's `-10 / 0 / 10` framing.

The 3D pass renders into an offscreen `RenderTexture` sized to the plot
rectangle, then composites it. Sampling that target with a point filter avoids
the white halo bilinear edge sampling produced.

### 5.2 Idle vs live

The head is drawn **flat at rest**. When it is silent there is no displacement to
show, so the surface collapses to a plane rather than displaying any decorative
pattern. `DisplayBlend` fades the live relief in and out over ~180 ms, with a
hysteresis band (0.004–0.02 energy), so a note decaying out settles to flat
instead of cutting abruptly.

### 5.2a The beater

A mallet is drawn at the strike point, so the impact is visible. Its placement is
derived from the same `(radius, azimuth)` the synth uses, which guarantees the
drawing cannot drift from the sound. Four parameters drive it:

| parameter | effect |
|---|---|
| `Strike` | radius of the contact point, 0 = centre, 1 = rim |
| `Stick Angle` | azimuth around the head in degrees |
| `Stick Height` | 0 = tip resting on the skin, 1 = raised (lifts by 2.4 units) |
| `Stick Tilt` | lean away from vertical, 0–85 degrees, default 58 |

The lean is applied **tangentially** — across the head rather than along the
radius — because a radial lean at the default azimuth points almost straight down
the camera axis and renders as a vertical stick however far the slider is pushed.
Leaning across the head puts the angle in the screen plane and also matches how a
mallet is actually held.

`Stick Height` and `Stick Tilt` are presentation-only and are asserted by the
tests to leave the audio bit-identical. `Stick Angle` reaches the audio path only
as the pattern's rotation, so it changes which lobes appear and not the sound;
the tests assert that it leaves every mode amplitude and the energy unchanged.

The stick jabs downward on impact: the renderer watches the snapshot's strike
counter and decays a 120 ms pulse, which is why the stick appears to hit rather
than teleport.

### 5.2b Tabs

The view area has two tabs, and the control panel and piano stay visible on both,
so the instrument is playable from either.

- **Membrane** — the 3D surface, camera controls, beater.
- **Bessel** — the head's live radial mode shapes.

The Bessel tab plots the head's live mode shapes in **two panels**, because a
membrane mode is a function of two coordinates and one panel could only show half
of it.

**Left: radial profile.** Every mode `J_n(k rho)` across normalised radius
`rho = r/R`. This is where the zeros are visible, and a curve's zero is a nodal
circle — which is exactly a mode frequency.

Two controls make this readable, and both exist because of a measured problem:

1. **Height and level are separate questions.** Scaling height by amplitude made
   the panel nearly useless: on Tabla Dayan, 18 of the 24 curves sat under 15% of
   the tallest, so they were visually flat on the axis and the tab appeared to show
   only a handful of curves. Height now shows the *shape* (every audible mode draws
   at full height by default) while **opacity** encodes the level. A "real level"
   toggle restores amplitude-proportional height for anyone who wants to read
   loudness off the plot instead.
2. **Colour groups by angular order `n`**, so the six families are distinguishable
   even when 20+ curves are on screen at once.

**Right: top-down surface.** The same modes summed with their angular parts,
`cos(n (phi - strike_phi))`, drawn as a filled disc. This is the shape actually
sounding, and it is where nodal diameters become visible — something the radial
profiles structurally cannot show, since they drop `phi` entirely. Four modes of
the same `n` family drew as four similar squiggles before this panel existed.

The disc is a **contour map, not a gradient**. A smooth gradient was tried first and
was reported, correctly, as "just colourful" — you could not tell where one lobe
ended. The field is now quantised into 11 bands with the band boundaries drawn as
outlines, and the zero set drawn as solid black. Those black lines *are* the nodal
circles and diameters, so the lobe count is countable at a glance. A colour key sits
on the left.

Two honest caveats about the right panel:

1. **In "all modes" it usually looks like a plain dome, and that is correct.** Right
   after a strike the axially symmetric fundamental genuinely dominates, measured
   at roughly twice the strongest angular mode, so the real surface *is* nearly a
   dome. Drawing something more interesting would be a lie.
2. **The toggle isolates the strongest mode**, showing it alone at full height and
   naming it with its nodal diameters. A dome communicates nothing about mode
   structure; isolating one mode makes the counts visible.

**Sign stability.** Both panels take the mode's *sign* from `Snapshot::phase_sign`,
which is fixed at the strike from the signed excitation `J_n(j_nm rho_s)`. They must
not derive a sign from `amplitude[]`: that is the rotating displacement, so its sign
flips once per cycle and the disc visibly strobes between polarity states — reported
as "constantly changing colours". `test_presets` asserts both that `phase_sign` is
stable for the life of a note and that `amplitude`'s sign does flip, so the reason
the field exists cannot be quietly removed.

**Signed excitation is also a physics fix, not only a display one.** The synth
previously took `fabs()` of the excitation, which made every mode start in phase.
Adjacent radial modes genuinely start in antiphase where the strike point sits
between two of their zeros, and discarding that sign collapses the modal sum into a
featureless dome. Measured on a rim strike, the signs now come out mixed (+14/−9)
rather than uniformly positive.

Four details matter for the tab to be legible and honest:

1. **Magnitude comes from the envelope, not the displacement.** The snapshot's
   `amplitude[]` is real-valued displacement, which crosses zero at the mode
   frequency; drawing it made every curve shimmer at audio rate, and summing it
   made the disc flicker to nothing between frames. `envelope[]` is the phasor
   magnitude, which decays smoothly. Only the *sign* is taken from the
   displacement, so a mode can still draw inverted.
2. **The divisor is a constant, not the frame peak.** Normalising by the loudest
   mode in the frame made the plot scale-invariant: every curve held its height
   for the whole note and the tab looked frozen. A fixed reference
   (`kDisplayReference`) means the decay is visible.
3. **Ghost curves** show the unit shape of the brightest families at low alpha, so
   the live curve is visibly a scaled version of something.

Camera input is suppressed on this tab (dragging a chart should not orbit
anything), and the tab needs no render target.

Tab selection is exposed to the standalone as `--tab 0|1` so both views can be
captured headlessly.

### 5.2c Prop lighting

raylib's built-in material shader is **unlit**: it copies the vertex colour
straight to `fragColor`. Every `DrawSphereEx` and `DrawCylinderEx` therefore
renders as a flat silhouette, which made the mallet look like a paper cutout.
Stacking offset primitives does not help either — the depth test hides every shell
inside the first.

`gui/prop_shader.cpp` is a small Blinn-Phong shader used only for solid props.
raylib's generated primitives already supply normals, so this costs one shader and
no geometry changes.

### 5.3 Interaction

| input | action |
|---|---|
| left-drag on plot | orbit (yaw / pitch), membrane tab only |
| shift + left-drag | pan |
| wheel over plot | zoom 0.35–4x |
| "reset view" | restore default camera |
| click a tab | switch between Membrane and Bessel |
| click / drag on piano | play notes, glissando between keys |
| `A W S E D F T G Y H U J K` | play a chromatic octave and a half |
| `O L P` | continue upward |
| `Z` / `X` | transpose the computer keyboard down / up an octave |
| `space` | choke the head |

Dragging on the plot never triggers a strike; the plot and the piano are
separate hit-test regions, and the tests assert that the piano's black keys
shadow the white keys beneath them.

---

## 6. CLAP surface

| extension | implementation |
|---|---|
| `clap.audio-ports` | 0 inputs, 1 stereo output |
| `clap.note-ports` | 1 input, CLAP / MIDI / MIDI-MPE dialects |
| `clap.params` | 12 params, value↔text, flush |
| `clap.state` | versioned blob, magic + count + 12 doubles |
| `clap.latency` | 0 |
| `clap.gui` | Win32, embedded and floating, resizable |
| `clap.timer-support` | 16 ms timer drives one frame per callback |

The DLL exports exactly one symbol, `clap_entry`, and imports **only Windows
system DLLs** — no `glfw3.dll`, no `libstdc++-6.dll`, no `libwinpthread-1.dll`.
This is asserted by inspecting the import table.

`clap_entry` must be declared `extern`: a namespace-scope `const` object has
internal linkage in C++ by default, which `dllexport` rejects.

---

## 7. Tests

Nine suites, all passing, run by `ctest`.

| suite | covers |
|---|---|
| `bessel` | J_n against reference values; 25 reference zeros to 1e-9; roots are roots (scaled by local slope); monotonicity in m |
| `loading` | the unloaded limit reduces EXACTLY to the Bessel zeros; loading only lowers pitch; monotone in density and patch size; tabla-like loading is measurably more harmonic; continuity across a density sweep; 40 random loading points are complete, finite and strictly ascending; degenerate inputs |
| `presets` | table integrity and unique names; every value inside its parameter range; tabla measurably more harmonic than timpani; applying a preset moves every mirrored value; unknown preset rejected; different presets render different audio; every preset renders finite, audible, bounded audio |
| `membrane` | partial ratios 1.593 / 2.135; rim vanishes; basis normalised to peak 1; centre strike excites no angular mode; fundamental axisymmetric; n=2 is pi-periodic |
| `synth` | 10 s stability at 4 tunings; silence before a strike; exact tuning at 4 sample rates (all within 0.00 cents); decay; choke; velocity scaling; strike position; stick angle drives the snapshot but not the sound; stick height/tilt leave audio bit-identical; snapshot monotonicity; per-preset 24-band spectral baseline; a steady 128-frame block and a loading-change block within the real 2.67 ms budget, with the solve timed off-thread |
| `params` | table integrity; normalised round-trip; clamping; text formatting; note naming; cents; MIDI |
| `ui` | band stacking; tab strip layout and hit tests; slot hit tests; piano tiling; black keys shadow white; chromatic key mapping |
| `display` | blend targets; hysteresis; no single-frame snap; degenerate input |
| `plot2d` | family colours; mode-shape sampling agrees with core `J_n`; rim vanishes; gain scales linearly; ghost equals unit shape; display gain is envelope-based, sign-correct, decay-visible and clamped; a real strike produces several visible curves and they flatten after decay |

Tuning accuracy is measured two independent ways: a Goertzel scan near the
expected frequency (reported in cents) and the partial-ratio table.

Two real bugs were found and fixed by these tests rather than by inspection:
the choke ramped the wrong way, and snapshot "energy" tracked oscillating
displacement instead of the phasor envelope (so it was not monotonic).

A third was found while building the Bessel tab: the zero finder reported the
trivial `J_n(0) = 0` at the origin as a mode frequency, because that point tests
as a sign change against a zero neighbour. The origin is now excluded explicitly.

Four more were caught while making the tab live, all of which had produced
silently wrong output:

- The Bessel tab normalised by the frame's peak, which made the plot
  scale-invariant: the entire note's decay was invisible and two screenshots at
  different frame counts came out byte-identical. Fixed with a constant reference.
- The tab animated from `amplitude[]`, which is real-valued displacement and
  therefore crosses zero at the mode frequency, so curves shimmered instead of
  breathing. `Snapshot` now also carries `envelope[]`, the phasor magnitude.
- `PropShader` and `MembraneRenderer` unloaded GL objects from their destructors,
  after `CloseWindow()`. That is a use-after-free on a dead context and crashed
  with heap corruption on every exit. Teardown moved to explicit
  `release_gpu()` / `destroy()` calls made while the context is current.
- `UnloadMaterial` was called on materials from `LoadMaterialDefault`, whose
  texture is raylib's shared default white texture. Unloading it freed memory
  still in use by every other material. Only the CPU-side struct is deleted now.

A sixth, and the most embarrassing, was caught while making the mallet more
horizontal: `Gui::stick_placement()` assigned the **normalised** parameter value
(0..1) directly into fields measured in degrees (0..360 and 0..85). The slider
moved, the label updated, and the geometry never changed, because a "tilt" of
0.58 degrees is visually identical to zero. Every field now goes through
`param_from_normalised`, and `test_ui` pins the mapping plus the requirement that
the default tilt is a visibly angled value.

---

## 8. Tools

| tool | purpose |
|---|---|
| `bassel_standalone` | the full instrument in its own window with real audio; also `--shot` for screenshots |
| `bassel_host` | headless CLAP loader: enumerates, activates, strikes, renders, checks NaN/peak, round-trips state, rejects truncated state |
| `render_wav` | offline render of one note to 16-bit WAV, with peak/RMS report |

---

## 9. Known constraints

1. **One GUI per process**, for the raylib reason in §3.4.
2. **Windows x64 only.** The window backend is Win32 and the build uses
   MinGW-w64. The core and the synth are portable C++20 and would run unchanged.
3. **No emulated GL**: raylib 5.5 needs OpenGL 3.3. The GUI reports a clear
   error and gives up rather than falling back to software.
4. **Embedded GUI resize** is honoured through `adjust_size`/`set_size`; a host
   that ignores resize hints will show the layout at the default 980x700.
5. `set_parent` is only accepted for `CLAP_WINDOW_API_WIN32`.

---

## 10. Build

See `README.md`. The build encodes three non-obvious workarounds, the first two
explained in `docs/probes.md`:

1. **GLFW IAT shim** — the MSYS2 `libraylib.a` was compiled against GLFW's
   *import* library, so all 73 GLFW calls go through `__imp_glfw*` IAT slots.
   Linking static GLFW cannot satisfy them, and linking the import library makes
   `glfw3.dll` a hard runtime dependency. `src/platform/glfw_iat_shim.cpp` is
   generated by `tools/gen_glfw_shim.ps1` and defines those slots as pointers to
   the static functions.
2. **Rescan link group** — the static archives reference each other circularly.
   Without `$<LINK_GROUP:RESCAN,...>` the link fails, and MinGW's UCRT
   `collect2` reports only `ld returned 5 exit status`, losing the actual
   undefined-symbol list.
3. **Embedded font data** — CMake runs `tools/embed_font.cmake` at build time to
   turn `third_party/fonts/JetBrainsMono-{Regular,Bold}.ttf` into byte arrays in
   `build/generated/`. `gui/font.cpp` loads them with `LoadFontFromMemory()`, so
   the plugin needs no font file at runtime. The generated translation units are
   build artefacts and are never committed.

---

## 11. Literate source (goweb)

`bassel.md` is the source of truth. It is a
[goweb](https://github.com/xyzzyapps/goweb) program: prose plus named chunks with
`file:` attributes. `goweb tangle bassel.md` writes the C++ tree. The tangled
files are committed, so a clean checkout builds with CMake alone; goweb is a
local editing tool and is not vendored or committed.

Workflow:

- Build goweb into `tools/goweb.exe`; the README shows the commands.
- Edit `bassel.md`.
- Run `tools/goweb.exe tangle bassel.md` to rewrite the tree.
- Run `git diff` to review the edit's effect on both the document and the
  generated sources. Tangle is idempotent: running it again with no edits must
  leave that diff unchanged, which is the drift check.
- Run `tools/goweb.exe render bassel.md -o docs/bassel.html` to publish the
  readable document.

Three constraints follow from the chunk syntax and are not style choices:

1. **LF, one trailing newline.** goweb normalises line endings and appends a
   newline to every output, so the tree must use LF and exactly one final
   newline. `.gitattributes` enforces this for the tangled paths.
2. **No literal double-angle token in chunk bodies.** goweb's reference scanner
   pairs any double-less-than with the next double-greater-than, even across
   lines. `synth.cpp` therefore writes the xorshift's shifts as multiply/divide
   by powers of two, which is bit-identical for `uint32_t`.
3. **Chunk names are labels, not module names.** `reverse` names each chunk after
   its basename and suffixes duplicates (`bessel`, `bessel-2`); the `file:`
   attribute is what selects the output path.

---

## Future work

Deliberately not done yet, listed so it is not mistaken for finished:

- **Two sticks on one membrane.** The longer-term goal is two beaters playing the
  same head at different points simultaneously, which is how tabla and mridangam
  are actually played. The head is shared — only the stick position, angle and
  height would be per-stick. Not started.
- **Eccentric loading** (`load_offset`): the bayan's syahi is off-centre, which is
  what lets the player press the bare side and glide the pitch. The solver already
  handles the concentric case; this needs the asymmetric boundary condition.
- **Palm pressure / pitch glide** as a real-time modulation rather than the
  current fixed `Pitch Drop`.
- **Kettle air coupling**, which is how a timpani gets its harmonic partials. The
  current timpani preset approximates the character with decay and damping.
- macOS and Linux GUI backends.
- Per-mode meters in the editor.