# bassel — limitations

Everything in this file is a known, verified shortcoming. Nothing here is
speculative. Each entry says what is wrong, how it was confirmed, what the user
experiences because of it, and what a fix would involve.

Ordered by severity: correctness and real-time safety first, then acoustic
fidelity, then scope.

Last audited: commit `d876778`.

**Fixed since that audit:** the two mode-ordering bugs in §2.11, the link-line
duplication that made the standalone fail to link, the preset button row replaced
by a dropdown, the dropdown's z-order (it was painted before the panel, which
covered 10 of its 12 rows), the Bessel tab's missing angular dimension, the disc
rendered as an unreadable gradient, the radial curves scaled so that 18 of 24 lay
flat on the axis, and the disc strobing because it derived polarity from the
rotating displacement. Everything else below still stands.

The strobing fix went deeper than the display: the synth had been discarding the
sign of the strike excitation with `fabs()`, so every mode started in phase. That
was a physics error, not only a rendering one, and it is recorded because it
survived several rounds of review.

---

## 1. Real-time safety

### 1.1 A loading change can overrun the audio deadline by 4x

**What.** `Synth::process()` calls `recalc_modes()`, and `recalc_modes()` may run
the loaded-membrane solver, which costs milliseconds. That is two problems in one:
an unbounded amount of work on the audio thread, and a blocking-free but
still-expensive root search inside the callback.

**Measured.** Changing `load_density` and then calling `process(512)`:

```
one process() call containing a loading change: 10.11 ms
budget for 512 frames at 48 kHz           = 10.67 ms
budget for 128 frames at 48 kHz           =  2.67 ms
```

At a 128-frame buffer this is a 3.8x overrun, and the work grows with `k_max`.
Every host that uses small buffers will drop out when a preset is clicked or the
Syahi sliders are dragged.

**Also.** `Synth::strike()` calls `recalc_modes()`. `strike()` runs on the audio
thread, so a note triggered immediately after a loading change pays the same cost.

**Why it is like this.** The solver was added after the `process()` structure
existed, and `modes_dirty_` already meant "recompute cheaply in `process()`" —
which was true when recalculating modes only meant some `pow()` calls. It stopped
being true when loading was introduced.

**Fix.** Resolve the solver off the audio thread and publish the resulting ratio
table through the same lock-free mechanism the GUI already uses. Concretely: keep
a `pending_ratios[]` + atomic generation counter written by the main thread, and
have `process()` pick up a completed table by swapping a pointer (double buffer).
`process()` must never call the solver. Until then, **drag the Syahi sliders with
a large buffer, or expect dropouts.**

### 1.2 The GUI reads `Synth` state from the main thread while audio may run

**What.** These plugin callbacks run on the main thread and read the synth's
parameter array directly, with no synchronisation:

| call site | reads |
|---|---|
| `gui_preset_index` | `synth.loading()` |
| `gui_instrument_name` | `synth.loading()` |
| `gui_apply_preset` | `synth.apply_preset()`, then `synth.param(i)` for every parameter |

`apply_preset()` also *writes* the parameter array and runs the solver, from the
main thread, concurrently with `process()` reading the same array.

**User experience.** In the worst case a preset click can produce a torn read of a
`double` parameter, or a mode table that is half updated while `process()` is
iterating it. In practice it usually works because the write is fast and the
values are small, which is exactly what makes it dangerous: it will fail rarely
and unpredictably.

**Fix.** Route every preset read and write through the existing pending queue
(`pending` in `plugin.cpp`), and keep a GUI-side copy of the loading parameters so
the selector can highlight without touching the synth. `apply_preset` should
enqueue, not apply.

### 1.3 The seqlock writer is correct but the reader can give up silently

**What.** `read_snapshot()` retries 128 times and then returns a zeroed snapshot.
If that happens during a loud note, the GUI shows a flat head and empty Bessel
curves for one frame.

**Measured.** Not observed in practice; the retry budget is far larger than the
write takes. It is listed because the failure mode is silent, not because it is
likely.

**Fix.** Publish a generation counter and let the reader reuse its previous
snapshot instead of reporting silence.

---

## 2. Acoustic fidelity

### 2.1 The visualisation does not show the loaded mode shapes

**What.** The sound uses the solver's partial ratios, but the 3D surface and the
Bessel tab's radial panel still draw `J_n(j_nm rho)` from `mode_table()`, i.e. the
**unloaded** Bessel basis, with only the frequencies changed.

**Confirmed.** `render.cpp:216` and `plot2d_draw.cpp` both call
`core::radial_shape` / `core::mode_table()`, which know nothing about `ratio_[i]`
or the patch.

**User experience.** Switch to Tabla Dayan and the picture is still the plain
Bessel surface. The syahi disc is drawn correctly and the pitch is right, but the
mode *shapes* shown are the unloaded ones. For a concentric patch the real modes
are `J_n(k_in rho)` inside the patch and `A J_n(k rho) + B Y_n(k rho)` outside, so
the curves should visibly kink at the patch edge and should not be normalised the
same way.

**Note.** The top-down disc added to the Bessel tab inherits this: it plots the
correct amplitudes but the unloaded shapes. This is now the most visible instance
of the problem, because the disc is presented as "the shape that is actually
sounding".

**Fix.** Extend `solve_loaded_modes` to return the inner and outer amplitudes as
well as `k`, then add a `loaded_radial_shape(loading, n, m, rho)` that evaluates
the pieced-together function. The renderer, the radial panel and the disc would
then match the sound. This is a contained change but touches the solver's API and
three drawing paths.

### 2.2 Damping is applied using the unloaded ratio, not the sounding one

**What.** In `recalc_modes()`:

```cpp
freq_[i] = tuning_hz_ * ratios_[i];            // loaded ratio: correct
const double t60 = decay * std::pow(md.ratio, -exponent);   // md.ratio: WRONG
weight_[i] = std::pow(md.ratio, -(0.35 + 0.9 * damping));   // md.ratio: WRONG
```

`md.ratio` is the plain Bessel ratio; it should be `ratios_[i]`, the ratio the
mode is actually sounding at.

**User experience.** On loaded instruments the spectral tilt of the decay and the
radiated weight are both wrong. A tabla preset decays as if its partials were at
the unloaded positions, so the high partials are damped by the wrong factor. The
effect is subtle rather than dramatic, which is why it has not been obvious.

**Fix.** Use `ratios_[i]` in both expressions. One-line change, but it alters every
loaded preset's timbre, so the presets' `damping` values would need re-checking.

### 2.3 Eccentric loading is not modelled, so the bayan does not "speak"

**What.** Real tabla bayan and mridangam heads have their syahi placed **off
centre**. Players then press the heel of the hand on the bare side and slide it,
gliding the pitch. That is the defining sound of the instrument (the `ghe` bol).
bassel only solves the **concentric** problem.

**Confirmed.** `Loading` has only `density_ratio` and `load_radius`; there is no
offset term, and the characteristic equation is derived in polar coordinates about
the centre.

**User experience.** The "Tabla Bayan" preset is a larger concentric patch plus a
fixed `Pitch Drop`. It is deep and it bends downward, but it cannot glide *up*,
cannot be modulated after the strike, and lacks the asymmetric timbre that makes
the bayan sound like speech.

**Fix.** Two separate pieces of work:
1. **Eccentric loading.** The boundary condition is asymmetric, so the angular
   part is no longer a clean `cos(n phi)`. A practical route is a Galerkin or
   finite-difference discretisation of the full 2D problem on the head, cached per
   loading, which also removes the need for the analytic radial solver.
2. **Palm pressure.** A real-time modulation of the effective tension in the
   unloaded region, driven by a parameter or mod source. The synth has no
   mechanism for time-varying mode frequencies beyond the current global
   `bend_`, which is a fixed attack curve.

### 2.4 Timpani has no kettle air coupling

**What.** A real timpani gets its near-harmonic partials from coupling the
membrane to the air mass in the bowl. bassel models only the membrane, so an
unloaded head is correctly inharmonic.

**User experience.** The "Timpani" preset sounds like a large soft drum with a
long decay, not like a timpani. It is the weakest preset by a clear margin.

**Fix.** Add a Helmholtz resonator coupled to the head: a second-order system whose
resonance pulls the membrane modes, with `bowl_volume` as a parameter. This is a
well-understood model (Rossing) and does not need the 2D solver.

### 2.5 Ghatam and other vessel drums are approximated as membranes

**What.** A ghatam is a clay pot; its resonances are those of a thick shell with a
neck, not a stretched membrane. The same applies to some folk drums and to the
`Idakka` and `Hudka` mentioned in the research.

**User experience.** The Ghatam preset captures a bright ringing character but not
the actual inharmonic clang of a pot. It will not fool anyone who knows the
instrument.

**Fix.** Out of scope for a membrane model. A separate modal body model (a bank of
fixed resonators excited by the strike) would be the correct approach, and would be
a sibling of `Synth`, not a variant of it.

### 2.6 The stepped-density model is an idealisation

**What.** Real syahi is applied in layers and its density varies continuously
across the patch. bassel uses a **uniform patch with a step** at `load_radius`,
because the continuous problem has no closed form.

**User experience.** Partial ratios land close to, but not exactly on, measured
values. The literature's own approximation has the same character (Ramakrishna &
Sondhi noted the density "decreases gradually").

**Status.** Accepted. Using the stepped model is a deliberate, documented choice,
not an oversight. The tests assert the *direction* and *monotonicity* of the
physics rather than claiming to reproduce any specific drum's measured spectrum.

### 2.7 Preset values are physically motivated, not measured

**What.** The constants in `presets.cpp` come from published ranges (syahi ≈ 8x
density, ≈ ¼ area) and were then tuned against the solver so the ratio tables land
in a plausible place. They are **not** fitted to recordings of real instruments.

**User experience.** A tabla player will hear that it is in the right family but is
not a specific instrument. There is no claim of sample accuracy anywhere.

**Fix.** If accuracy matters, the honest route is to fit `load_radius`,
`load_density` and the modal damping to recorded strokes per instrument, and store
the result as a preset table. That requires recordings and is a research task, not
a coding task.

### 2.8 Beater noise, not beater physics

**What.** The attack transient is lowpassed white noise with a fixed decay, scaled
by `Beater`. It is not a model of a stick hitting a skin.

**User experience.** The attack is convincing enough at moderate settings but does
not change character with strike position the way a real stroke does, and cannot
produce the difference between a fingertip, a stick and a brush.

**Fix.** Excitation shaping: filter the transient by strike radius and velocity, and
add a short contact-time term that modifies the initial modal amplitudes rather
than only adding noise.

### 2.9 Only one head, no shell, no snare interaction

**What.** Mridangam, dholak and dhol are two-headed instruments, and the mridangam
has straw in the rim gap that produces a deliberate snare-like buzz. bassel models
a single ideal membrane with no second head and no sympathetic elements.

**User experience.** The Mridangam preset has a longer decay but no buzz and no
two-head coupling. The Dholak preset cannot produce the characteristic slide
between its two heads.

**Fix.** A second coupled membrane plus a filtered noise "buzz" excitation would
cover most of it. This is where the two-stick work and this work meet: a two-headed
drum is a different feature from two sticks on one head.

### 2.10 Ghost curves and the membrane colour scale are heuristics

**What.** The Bessel tab normalises against a hard-coded `kDisplayReference`
(0.45) rather than anything calibrated. The membrane colour scale normalises per
frame by the peak height.

**User experience.** Loudness changes are not displayed absolutely; a quiet stroke
after a loud one appears at similar height. Tuning the reference changes how the
tab reads.

**Fix.** Calibrate the reference against a known full-velocity strike, and label
the colour scale with actual displacement units.

### 2.11 The solver's mode ordering was broken, and the fix is only as good as its test

**What (fixed, recorded for the lesson).** Two bugs compounded:

1. `loaded_partial_ratios` used a fixed search bound `k_max = 14.0`, but the 24
   modes the synth uses span `k` from 2.40 to 18.98. Every loaded preset therefore
   returned fewer than 24 modes (as few as 18).
2. The synth filled the gap with *unloaded* Bessel ratios, which are smaller than
   the solver's, so the mode list came out of frequency order. Measured on Dhol:
   `6.231, 6.153` — descending.

**Why it mattered musically.** The partials that were scrambled are exactly the
high ones that give a drum its attack character. The bug was inaudible on the
tabla presets (which happened to return all 24) and audible as a slightly wrong
tail on Dhol, Ghatam and Dholak.

**Status.** Fixed. The bound is derived from the requested orders, and the synth
now refuses to mix loaded and unloaded ratios, keeping the previous table and
logging instead. `test_presets` asserts completeness, ascending order and
difference-from-unloaded for every preset.

**Residual limitation.** The ordering guarantee is only tested at the twelve
preset points, not across the whole continuous parameter space. A pathological
`(load_radius, load_density)` pair outside the presets could still produce a
duplicate or near-duplicate root that the dedup threshold (`1e-6`) accepts. Not
observed, but not proven either.

---

## 3. Platform and packaging

### 3.1 Windows x64 only

The GUI backend is Win32 (`gui/w32_host.cpp`) and the build is MinGW-w64 UCRT.
The `core/` layer is portable C++20 and would compile unchanged, but the windowing,
the GLFW IAT shim and the CMake setup are Windows-specific.

**Fix.** A Cocoa and an X11 backend behind the existing `gui/platform.hpp`
opaque-handle boundary. The boundary was designed for this, so it is contained.

### 3.2 One GUI per process, by design

raylib keeps window, GL context, font and shader state in file-scope statics. A
second plugin instance requesting an editor reports failure and logs one warning;
its audio still works. This is an accepted consequence of choosing raylib and is
recorded in `docs/probes.md`.

**User experience.** Two tracks with bassel open cannot both show the editor.

### 3.3 The GLFW shim is generated, not maintained

`src/platform/glfw_iat_shim.cpp` is produced by `tools/gen_glfw_shim.ps1` from the
vendored `libraylib.a`. If raylib is upgraded, the shim must be regenerated or the
link fails — and it fails with only `ld returned 5 exit status`, because the UCRT
`collect2` crashes while formatting the diagnostic.

**Mitigation.** Documented in `docs/probes.md` and `SPEC.md`. The failure is silent,
so this is a genuine trap for anyone upgrading raylib.

### 3.3a That same silent link failure also hides ordinary mistakes

**What.** Because a failed link reports `ld returned 5` with no diagnostic, three
distinct problems all looked identical during development:

- circular static-archive dependencies (needs a rescan group),
- the same archive listed twice, once outside the group,
- **the output `.exe` being locked by a running instance of itself.**

The third wasted real time: the build "failed" repeatedly while an earlier
standalone was still running and holding the file. The workaround is to check for a
running process before trusting a link error. This is a toolchain defect, not a
bassel defect, but it is recorded here because it will catch the next person.

### 3.4 Requires OpenGL 3.3

There is no software fallback. `Gui::create` reports "no OpenGL 3.3 context" and
gives up; the plugin still processes audio. On a machine with no GL 3.3 driver the
instrument is usable but invisible.

### 3.5 No installer, no code signing

The build produces `bassel.clap` and a set of tools. Distribution is "copy the file
into your CLAP folder". Nothing is signed, so some hosts will warn.

---

## 4. Interaction gaps

### 4.1 Two sticks on one membrane is not implemented

This is the agreed next feature, not a defect. Recorded here so its absence is
explicit: the instrument has **one** mallet, one strike point, and one voice. Two
sticks on the *same* head at *different* points simultaneously — which is how tabla
and mridangam are played — would need per-stick position/angle/height with a shared
membrane, as agreed.

### 4.2 Computer keyboard velocity is fixed

Every computer-keyboard note is struck at velocity 1.0. There is no velocity
sensitivity, so those notes have no dynamics. MIDI notes carry real velocity.

### 4.3 No MIDI learn, no note range configuration

The mapping is a fixed chromatic layout starting at C1, transposable with Z/X.
There is no way to remap it or to restrict the playable range.

### 4.4 Preset selection cannot be automated

Presets are a GUI concept. There is no CLAP parameter for "instrument", so a host
cannot sequence a change from tabla to dhol, and no preset is recorded in the state
beyond the parameter values it happened to set.

**Fix.** Either expose the preset as an enumerated parameter with a stepped range,
or keep it GUI-only and document that automation should target the loading
parameters directly.

### 4.5 No visual feedback for the loaded mode shapes

Covered in 2.1, but from the user's side: there is nothing on screen that shows a
mode kinking at the patch edge, because the renderer cannot draw one.

### 4.6 The Bessel tab's y axis has no units

It shows a normalised "mode shape" between -1 and 1. Real displacement is in some
arbitrary unit, and the reference is a magic constant (`kDisplayReference`, 0.45).

In the default "full shape" mode the y axis is a pure shape, so the lack of units
is honest. In "real level" mode the heights are proportional to the module
envelopes, which are themselves unnormalised phasor magnitudes, so the axis has no
physical meaning there either.

---

## 5. Testing gaps

### 5.1 No audio regression baseline

The tests assert *properties* (finite, bounded, harmonic, monotone) rather than
comparing against stored renders. A change that alters the timbre of every preset
in a musically bad way would still pass all nine suites.

**Fix.** Store a reference render per preset and assert spectral distance against
it, with a tolerance wide enough to survive intentional retuning.

### 5.2 The real-time violation in 1.1 has no automated guard

There is no test that runs `process()` under a deadline. The 10.11 ms figure was
measured by hand. A test that renders with a fake 2.67 ms budget and fails on
overrun would have caught it at the time the solver was added.

**Fix.** Add a timing assertion to `test_synth`, measured with a monotonic clock on
a large number of blocks so it is stable.

### 5.3 The GUI is not tested beyond geometry

`test_ui` covers layout and hit tests. Nothing exercises the actual drawing, the
preset bar interaction, or the frame loop. Bugs in drawing are found by taking a
screenshot and looking at it — which is how the inverted frame, the flat membrane
and the invisible stick were all found.

### 5.4 No host compatibility matrix

Verified against the bundled `bassel_host` only. REAPER, Bitwig and Element have
not been tried, so embedding, `set_parent`, resize behaviour and timer-based
rendering are unproven in a real host. `bassel_host` deliberately advertises almost
no host extensions, so the extension-negotiation paths are untested.

---

## 6. Deliberate non-goals

Listed so they are not mistaken for missing work:

- **Not a sampler.** No recorded samples, no sample loading. Every sound is
  synthesised from the membrane model.
- **Not sample-accurate to any specific instrument** (2.7).
- **No physical modelling of the stick, hand or room.** One convolution-free dry
  output, no reverb.
- **No multi-mic or positional pickup.** The head is reduced to a single mono sum.
- **CLAP only.** No VST3 or AU wrapper.
- **No preset file format.** Presets are compiled in.

---

## Summary table

| # | limitation | severity | effort to fix |
|---|---|---|---|
| 1.1 | solver runs on the audio thread, 4x overrun | **high** — causes dropouts | medium |
| 1.2 | GUI reads/writes synth state unsynchronised | **high** — rare corruption | small |
| 2.2 | damping uses the unloaded ratio | **medium** — wrong timbre on every loaded preset | tiny |
| 2.1 | visualisation shows unloaded mode shapes | **medium** — picture contradicts sound | medium |
| 2.3 | no eccentric loading, bayan does not speak | **medium** — missing the bayan's signature | large |
| 2.4 | no kettle coupling, timpani is weak | **medium** | medium |
| 4.4 | presets cannot be automated | **medium** | small |
| 1.3 | snapshot reader can silently give up | low | tiny |
| 2.5 | vessel drums approximated as membranes | low | large |
| 2.6 | stepped-density idealisation | low (accepted) | research |
| 2.7 | presets not fitted to recordings | low (accepted) | research |
| 2.8 | beater is noise, not physics | low | small |
| 2.9 | single head, no shell or snare | low | large |
| 2.10 | colour scale and tab reference are heuristics | low | small |
| 2.11 | mode ordering only guaranteed at the 12 presets | low (fixed, residual) | small |
| 3.3a | link failures are silent, hides ordinary errors | low (toolchain) | workaround |
| 3.x | Windows only, one GUI per process, GL 3.3, unsigned | low (platform) | large |
| 4.1 | two sticks not implemented | feature, agreed next | medium |
| 4.2–4.6 | velocity, MIDI learn, units, feedback | low | small |
| 5.x | no audio baseline, no RT guard, GUI untested, hosts unproven | low (process) | small–medium |

**If only three things are fixed:** 1.1, 1.2 and 2.2. The first two are audible
bugs waiting to happen in a real session; the third is one line and makes every
Indian preset sound correct.