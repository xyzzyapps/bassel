# bassel — limitations

Everything in this file is a known, verified shortcoming. Nothing here is
speculative. Each entry says what is wrong, how it was confirmed, what the user
experiences because of it, and what a fix would involve.

Ordered by severity: correctness and real-time safety first, then acoustic
fidelity, then scope.

Last audited: 2026-12, after the Phase 13 fixes.

The strobing fix went deeper than the display: the synth had been discarding the
sign of the strike excitation with `fabs()`, so every mode started in phase. That
was a physics error, not only a rendering one, and it is recorded because it
survived several rounds of review.

---

### 2.3 (partly fixed) Eccentric loading is solved approximately; palm pressure is a global bend

`Patch Offset` now drives a 35-mode Galerkin projection of the off-centre head,
validated against the analytic solver to 0.76% at zero offset. `Pressure` adds a
decaying tension change after the strike (up to a five percent pitch drop, 0.4 s
half-life), but it is a global pitch scale, not the local deformation of a hand.
Caveats: the projection is truncated to 35 modes, the eccentric mode identities
used for display are approximated by index, and the shape table assumes a
concentric patch.

### 2.4 (partly fixed) Timpani has an air-spring kettle, not a Helmholtz resonator

**What.** A real timpani gets its near-harmonic partials from coupling the
membrane to the air mass in the bowl. bassel now models the quasi-static part of
that coupling (`Kettle`): cavity pressure proportional to the net volume the
axially symmetric modes displace, pushing back as a spring, plus a damped
Helmholtz air resonance driven by the head's volume velocity and radiated on top.
The Timpani preset sets it to 0.55 and Bass Drum to 0.20. The air resonance is
two-way: the cavity pressure pushes back on the head modes as well as radiating.
`Bowl` now scales the resonance frequency, and a stability sweep checks the
coupled heads and kettle across tunings up to 400 Hz. The feedback is still
attenuated empirically rather than from a derived bound, and the near-harmonic
ladder of a real timpani is only approximated.

**User experience.** The "Timpani" preset sounds like a large soft drum with a
long decay, not like a timpani. It is the weakest preset by a clear margin.

**Fix.** Add a Helmholtz resonator coupled to the head: a second-order system whose
resonance pulls the membrane modes, with `bowl_volume` as a parameter. This is a
well-understood model (Rossing) and does not need the 2D solver.

### 2.5 (partly fixed) Ghatam and other vessel drums are approximated as membranes

**Update.** A six-mode vessel body bank now runs alongside the membrane (`Body`
parameter), using the inextensional ring-mode ratios of a thin cylindrical shell
(Rayleigh: `m(m^2-1)/sqrt(m^2+1)`) rather than invented constants. It is still
scaled relative to the head's fundamental rather than derived from a specific
shell's geometry and material. The Ghatam preset now sets it (0.7).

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

### 2.8 (partly fixed) Beater noise, not beater physics

**Update.** The noise is now shaped by the stroke: its low-pass coefficient rises with strike radius and velocity, and its decay shortens with velocity, so rim strikes and hard strokes are brighter. It is still gated noise, not a contact model.

**What.** The attack transient is lowpassed white noise with a fixed decay, scaled
by `Beater`. It is not a model of a stick hitting a skin.

**User experience.** The attack is convincing enough at moderate settings but does
not change character with strike position the way a real stroke does, and cannot
produce the difference between a fingertip, a stick and a brush.

**Fix.** Excitation shaping: filter the transient by strike radius and velocity, and
add a short contact-time term that modifies the initial modal amplitudes rather
than only adding noise.

### 2.9 (partly fixed) Two coupled heads and snare wires; no shell

**What.** Mridangam, dholak and dhol are two-headed instruments with a shell
between the heads. bassel now runs a second modal head (`H2 Pitch`, `Coupling`),
snare wires (band-passed noise gated by the summed envelope of both heads,
`Wires`), and ships a `Two-Headed Drum` preset. Each head now has its own loading (`H2 Syahi`, `H2 Mass`) and is solved
separately. The heads also share an enclosed-air stiffness: both displace one
cavity pressure, which pushes both back. What is still missing is a resonant
cavity with a volume parameter (the air is quasi-static), a modelled shell, and
shared losses: each head keeps its own decay.

**User experience.** The Mridangam preset has a longer decay but no buzz and no
two-head coupling. The Dholak preset cannot produce the characteristic slide
between its two heads.

**Fix.** A second coupled membrane plus a filtered noise "buzz" excitation would
cover most of it. This is where the two-stick work and this work meet: a two-headed
drum is a different feature from two sticks on one head.

### 2.10 (partly fixed) Ghost curves and the membrane colour scale are heuristics

**Update.** `kDisplayReference` is now calibrated (0.39) from a full-velocity Tabla Dayan strike, measured one block after the hit. The membrane colour scale still normalises per frame by the peak height, so loudness is not shown absolutely.

**What.** The Bessel tab normalised against a hard-coded reference rather than
anything calibrated. The membrane colour scale normalises per frame by the peak
height.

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

**Residual limitation.** `test_loading` now sweeps 40 deterministic random
loading points and asserts a complete, ascending, finite list. That is evidence
across the parameter space, not a proof: the root scan still steps at a fixed
0.01 in `k`, so two roots closer than one step could in principle be skipped,
and the dedup threshold is `1e-6`.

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

**Mitigation.** Documented in `docs/probes.md` and `bassel.md`. The failure is silent,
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

### 4.6 (fixed) The Bessel tab's y axis had no units

**Status. Fixed.** The axis is labelled `a.u.` (arbitrary units), which is the
honest description of both a peak-normalised shape and a level relative to the
display reference.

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
| 2.3 | eccentric loading missing (palm pressure added) | **medium** — missing the bayan's signature | large |
| 2.4 | kettle air spring added, no Helmholtz resonance yet | **medium** | medium |
| 4.4 | presets cannot be automated | **medium** | small |
| 2.5 | body resonator bank added; still not a shell modal model | low | large |
| 2.6 | stepped-density idealisation | low (accepted) | research |
| 2.7 | presets not fitted to recordings | low (accepted) | research |
| 2.8 | beater is noise, not physics | low | small |
| 2.9 | shell coupling missing (two heads and wires modelled) | low | large |
| 2.10 | colour scale and tab reference are heuristics | low | small |
| 2.11 | mode ordering swept at 40 random points, not proven | low (residual) | small |
| 3.3a | link failures are silent, hides ordinary errors | low (toolchain) | workaround |
| 3.x | Windows only, one GUI per process, GL 3.3, unsigned | low (platform) | large |
| 4.2, 4.3, 4.4 | key velocity, MIDI learn, preset automation | low | small |
| 5.x | audio baseline and real-budget RT guard added; GUI untested, hosts unproven | low (process) | small–medium |

**What is left:** no high-severity item. Next, 2.1 (show the loaded shapes) and
2.3 (the bayan's hand) buy the most musical fidelity, and 2.9/2.4/2.5 (second
head, kettle, vessel body) are the agreed drum-family work.