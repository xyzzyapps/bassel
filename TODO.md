# bassel — task list

Approved decisions:
- Beater stick with configurable position; head flat at rest; Bessel tab.
- CLAP instrument, C++20, ucrt64 g++ toolchain.
- GUI: raylib 5.5.0 static (GLFW + OpenGL 3.3), embedded child window via `SetParent`.
- One raylib GUI per process (raylib is process-global). Additional instances report no GUI.
- CLAP headers vendored to `third_party/clap`. Namespaces for isolation.
- Idle display shows a static reference-style mode; live animation when struck.

## Phase 0 — feasibility probes  (results: docs/probes.md)
- [x] P0.1 Compile+link raylib with ucrt64 gcc. BLOCKED by import-lib GLFW; solved with generated IAT shim.
- [x] P0.2 `InitWindow(hidden) -> GetWindowHandle -> SetParent(child)` embed + resize verified.
- [x] P0.3 Plugin DLL exports only `clap_entry`; imports only system DLLs.
- [x] P0.4 `TakeScreenshot` unusable; use `LoadImageFromScreen` + `ExportImage`.
- [x] P0.5 Record process-global single-GUI constraint.

## Phase 1 — scaffolding
- [x] 1.1 Vendor CLAP 1.2.10 (MIT) into `third_party/clap`.
- [x] 1.2 CMake: `bassel.clap`, `bassel_host`, `bassel_standalone`, `render_wav`, tests.
- [x] 1.3 `.gitignore`, `git init`.

## Phase 2 — core
- [x] 2.1 `log`: levelled timestamped file log, OutputDebugString mirror.
- [x] 2.2 `bessel`: J_n (series / asymptotic / recurrence), zeros by scan+bisect.
- [x] 2.3 `membrane`: mode table, normalised radial basis, strike excitation.
- [x] 2.4 `synth`: 24-mode phasor bank, beater burst, pitch drop, DC block, choke.
- [x] 2.5 `params`: 7 params, normalised mapping, note-name text.
- [x] 2.6 seqlock snapshot for the GUI.

## Phase 3 — plugin
- [x] 3.1 `plugin.cpp`: descriptor, factory, lifecycle, stem process.
- [x] 3.2 params extension + PARAM_VALUE handling.
- [x] 3.3 audio ports (0 in, 1 stereo out), note ports, latency.
- [x] 3.4 state extension (versioned blob; truncation rejected).
- [x] 3.5 GUI extension + timer support; single-GUI guard; embed/floating.

## Phase 4 — GUI
- [x] 4.1 Window create, embed, floating, resize, teardown.
- [x] 4.2 Surface: diverging colormap, wireframe, axes box, render-to-texture.
- [x] 4.3 Camera orbit / pan / zoom / reset.
- [x] 4.4 Sliders with hit-testing state machine.
- [x] 4.5 Frame loop via host timer; idle/live crossfade.

## Phase 5 — playability
- [x] 5.1 On-screen two-octave piano, mouse + drag glissando.
- [x] 5.2 Computer keyboard mapping, Z/X transpose, space choke.
- [x] 5.3 Standalone with real audio device (lock-free param/note queues).
- [x] 5.4 Headless screenshot mode.

## Phase 6 — tools
- [x] 6.1 `bassel_host`: enumerate, activate, strike, render, NaN scan, state round-trip.
- [x] 6.2 `render_wav`: offline render with peak/RMS report.

## Phase 7 — tests
- [x] 7.1 Bessel zeros vs reference to 1e-9; roots are roots.
- [x] 7.2 Membrane: ratios, rim vanish, normalisation, excitation.
- [x] 7.3 Synth: 10 s stability, exact tuning (0.00 cents), decay, choke, velocity.
- [x] 7.4 Params: round-trip, clamping, text, note names, cents.
- [x] 7.5 UI: band stacking, slot hits, piano tiling, black-key shadowing, key map.
- [x] 7.6 Display: blend targets, hysteresis, no snap.

## Phase 8 — docs & verification
- [x] 8.1 `SPEC.md` with architecture diagrams, DSP maths, contracts.
- [x] 8.2 `README.md` build/run/play instructions.
- [x] 8.3 Screenshots in `docs/` compared with the reference image.
- [x] 8.4 Warnings clean (`-Wall -Wextra`), 6/6 test suites pass.
- [x] 8.5 Git commits.

## Phase 9 — beater and Bessel tab
- [x] 9.1 Stick parameters: `stick_azimuth`, `stick_height`, `stick_tilt` (12 params total).
- [x] 9.2 3D mallet at the strike point, driven by radius + azimuth.
- [x] 9.3 Stick jabs on impact via the snapshot strike counter.
- [x] 9.4 Head flat at rest; live relief faded by `DisplayBlend`.
- [x] 9.5 `plot2d`: sampling, axis mapping, zero extraction (raylib-free, tested).
- [x] 9.6 Bessel tab: J0..J3, 0.5*cos reference, legend, grid, zero ticks, caption.
- [x] 9.7 Tab bar with hit testing; camera input disabled on the 2D tab.
- [x] 9.8 `--tab` and repeatable `--set` flags on the standalone.
- [x] 9.9 Tests: plot2d suite, stick azimuth/height/tilt in synth suite, tab hits in ui suite.
- [x] 9.10 Docs updated (SPEC, README).

## Phase 10 — live Bessel tab, lit mallet
- [x] 10.1 `Snapshot.envelope[]`: per-mode phasor magnitude, so level displays do not shimmer.
- [x] 10.2 Bessel tab rewritten as live radial mode shapes scaled by envelope.
- [x] 10.3 Fixed scale-invariant normalisation that hid the decay entirely.
- [x] 10.4 Ghost curves for the two brightest radial families.
- [x] 10.5 Blinn-Phong prop shader; raylib's default material is unlit.
- [x] 10.6 Mallet geometry: head first, shaft from the top of the head, grip band.
- [x] 10.7 Default tilt 32 degrees, so it reads as a stroke.
- [x] 10.8 Fixed teardown crashes: GL objects unloaded after `CloseWindow()`.
- [x] 10.9 Fixed `UnloadMaterial` on default materials (shared texture double free).
- [x] 10.10 Fixed shot mode bypassing the note queue, so no capture had a ringing head.
- [x] 10.11 Tests updated for the new API; 7/7 pass, warning-free.

## Phase 11 — loaded membranes (the Indian drums work)
- [x] 11.1 `loading`: composite-membrane eigenvalue solver (stepped density).
- [x] 11.2 Outer region by ODE integration instead of `Y_n`, with the unloaded limit as the proof.
- [x] 11.3 Rejected the hand-rolled `Y_n` series after it was wrong twice; documented why.
- [x] 11.4 Cut solver cost 65 ms -> 2.9 ms (16 integration steps per wavelength).
- [x] 11.5 `load_radius` / `load_density` parameters; synth takes partials from the solver.
- [x] 11.6 Twelve presets with per-instrument acoustic notes.
- [x] 11.7 Preset bar in the GUI, 12 buttons fit at default width.
- [x] 11.8 Presets wired through the plugin (params rescan) and the standalone.
- [x] 11.9 New test suites: `loading` (9 checks), `presets` (6 groups); 9/9 pass.
- [x] 11.10 Verified spectra differ: tabla dayan's 2nd partial lands at ~2x (an octave).
- [x] 11.11 Docs: SPEC physics section, README instrument table.

## Phase 12 — JetBrains Mono + goweb literate rewrite
- [x] 12.0 Decisions: embed Regular+Bold TTF; clone/build goweb locally (ignored); one `bassel.md`; commit tangled C++ sources; C++ scope only.
- [x] 12.1 Vendor JetBrains Mono Regular + Bold + OFL licence into `third_party/fonts/`.
- [x] 12.2 CMake embeds the TTFs as generated byte arrays (no runtime font files).
- [x] 12.3 `gui/font` leaf: load from memory, `draw_text` / `measure_text` wrappers, held while the GL context is current.
- [x] 12.4 Replace every `DrawText` / `MeasureText` in `gui.cpp` and `plot2d_draw.cpp`.
- [x] 12.5 Verify: build, ctest (9/9), headless screenshots, import table unchanged.
- [x] 12.6 Clone + build goweb into ignored paths; no goweb files committed.
- [x] 12.7 Generate one big `bassel.md` with `goweb reverse`; add prose and section headings.
- [x] 12.8 Tangle reproduces every committed source byte-for-byte; build + tests still pass (9/9).
- [x] 12.9 Update SPEC/README with font + literate workflow. Commit on the user's signal.
- [x] 12.10 Render `docs/bassel.html` with `goweb render`; link it from README/SPEC.


## Phase 13 - audit fixes (approved, done)

- [x] 13.1 GUI notes, presets, gestures and parameter edits go through an SPSC event ring (plugin and standalone); the shared-counter lost-update race is gone.
- [x] 13.2 The GUI never touches `Synth`: the preset selector derives loading from the atomic parameter mirror.
- [x] 13.3 No logging, allocation or mutex on the audio path: the Bessel zero cache and membrane norms are read-only after warm-up.
- [x] 13.4 `ratios_` starts from the unloaded table, so a failed solve can no longer silence the instrument; dead validity flag removed.
- [x] 13.5 The beater noise state persists across `process()` calls instead of reseeding every block.
- [x] 13.6 Space now chokes the head: the GUI has a `choke` callback queued to the audio thread.
- [x] 13.7 Radial basis cached per frame in the membrane renderer and in a lookup table for the Bessel disc.
- [x] 13.8 The plugin GUI no longer paces frames (`SetTargetFPS` removed); the standalone loop sleeps 16 ms itself.
- [x] 13.9 Sliders report only real changes, and the plugin emits CLAP parameter and gesture events instead of rescanning every frame.
- [x] 13.10 `last_strike_count_` is a renderer member; the no-op term in the normal tangent is removed.
- [x] 13.11 The membrane tab title names the loudest ringing mode instead of a fixed `J2(j22 r)`.
- [x] 13.12 The snapshot reader returns its last coherent frame instead of blanking after the retry budget.
- [x] 13.13 Docs refreshed (this file, README tangle command, SPEC threading, LIMITATIONS).
- [x] 13.14 Found while rewriting the parameter path: CLAP parameter values are physical, but `publish_param` treated them as normalised. Fixed: parameter events now carry physical values end to end.

## Phase 14 - stabilisation batch (approved, done)

- [x] 14.1 LIMITATIONS 2.2: decay and radiated weight use the sounding ratio; preset baseline regenerated.
- [x] 14.2 LIMITATIONS 5.1: per-preset 24-band spectral fingerprint in `test_synth`.
- [x] 14.3 LIMITATIONS 5.2: steady-state 128-frame deadline guard plus a loading-change canary (real budget still blocked by 1.1).
- [x] 14.4 LIMITATIONS 2.11: 40-point deterministic parameter-space sweep in `test_loading`; min gap about 7e-4.
- [x] 14.5 Display test floor adjusted (20 to 12 audible modes) after the damping fix, with the reason recorded in the test.

## Phase 15 - solver off the audio thread (approved, done)

- [x] 15.1 Loading parameters are atomic; `loading()` reads them without racing the audio thread.
- [x] 15.2 `Synth::solve_loading()` solves on a non-audio thread and publishes the ratio table under a seqlock.
- [x] 15.3 `process()`/`strike()` only adopt the published table; measured 0.006 ms per loading change against the 2.67 ms budget.
- [x] 15.4 The plugin runs the solve from the main thread (`host->request_callback`, timer, `on_main_thread`); the standalone from its UI loop.
- [x] 15.5 `test_synth` now asserts the real budget for both the steady and loading-change blocks, and times the solve separately (39 ms).

## Phase 16 - 2.9 first slice: snare wires (approved, done)

- [x] 16.1 `Wires` parameter (id 12) and per-preset wire amounts; Snare Drum 0.9, Kanjira 0.35, Mridangam 0.25, Dholak 0.20, Dhol 0.10.
- [x] 16.2 Band-passed noise gated by the head's envelope; skipped entirely at zero so the output is bit-identical.
- [x] 16.3 State format bumped to `BASSEL02`; `BASSEL01` blobs still load (missing Wires takes its default).
- [x] 16.4 Tests: wires change the sound, stay finite and bounded; preset spectral baseline regenerated for the five affected rows.

## Phase 17 - 2.9 second slice: coupled second head (approved, done)

- [x] 17.1 Second modal bank (`y1b_`, `y2b_`, `freq_b_`, `decay_b_`) with its own tuning offset.
- [x] 17.2 Symmetric per-sample exchange between matching modes; stable for the coefficient below 0.5 (max is 0.25).
- [x] 17.3 `H2 Pitch` and `Coupling` parameters (ids 13, 14); state magic `BASSEL03`, with `BASSEL01`/`BASSEL02` still accepted.
- [x] 17.4 Snapshot and energy sum both heads.
- [x] 17.5 Tests: second head silent without coupling, coupling changes the sound, output finite and bounded.

## Next up - 2.9 remaining (approved, design only)

- [x] Shell/air coupling between the heads: a shared quasi-static cavity pressure (rank-2 air stiffness) added to the lumped exchange.
- [ ] Remaining: resonant cavity with a volume parameter, modelled shell, shared losses.
- [ ] Second head excites the wires too, not only the first.
- [x] Two-headed preset (`Two-Headed Drum`, coupling 0.55, second head a fifth below).
- [x] Per-head loading: `H2 Syahi`/`H2 Mass` (ids 23-24), a second solved ratio table published through the same seqlock, and a test that it changes the sound with coupling on.
- [x] Two-row parameter panel when there are more than 12 slots; slider margins now derive from the label/value text height. Verified at 560 px with a screenshot (`--size` flag added to the standalone): labels no longer collide.
- [x] Migration test for `BASSEL01`/`BASSEL02`/`BASSEL03` state blobs: `bassel_host` builds each old header plus default values and asserts `state->load` accepts them.

After that: 2.4 (kettle resonator), then 2.5 (vessel modal body as a sibling engine).

## Phase 18 - 2.4 first slice: kettle air spring (approved, done)

- [x] 18.1 `Kettle` parameter (id 15) and volume weights for the n = 0 modes (the only ones that displace net air).
- [x] 18.2 Symplectic velocity kick from the cavity pressure; stiffness scales with tuning squared so the character is pitch-independent.
- [x] 18.3 Tests: coupling changes the sound, stays finite and bounded at 0.9 and 1.0, stable at 30 Hz and 400 Hz.
- [x] 18.4 `Preset` gained a `kettle` field; Timpani uses 0.55 and Bass Drum 0.20; their spectral baseline rows were regenerated.
- [x] 18.5 One-way Helmholtz air resonance driven by the head's volume velocity, damped so it cannot destabilise the bank.
- [ ] 18.6 Remaining: two-way coupling (the resonance pulls the head's partials) and a bowl-volume parameter.

## Phase 19 - 2.5 first slice: vessel body bank (approved, done)

- [x] 19.1 `Body` parameter (id 16) and a four-resonator inharmonic body bank in the synth.
- [x] 19.2 Body resonators are struck directly, decay quickly, and are skipped at zero (baseline unchanged).
- [x] 19.3 Tests: body changes the sound, stays finite and bounded.
- [ ] 19.4 Remaining: a true shell modal model as a sibling engine, a `Preset` body field, and the Ghatam preset wiring.

## Approved next batch (not started)

- [ ] 4.1 Two sticks: additive strike, per-stick radius/azimuth, per-mode angular phase in the snapshot, two mallets drawn.
- [x] 2.3 Eccentric loading and palm pressure: `eccentric_partial_ratios` (35-mode Galerkin, 0.76% against the analytic solver at zero offset), `Patch Offset` parameter wired into `solve_loading`, `Pressure` global bend, state format v4 with prefix-compatible loading. Remaining caveats: eccentric display shapes are approximate.
- [x] 2.1 Draw the loaded mode shapes: `LoadedShapes` table, loaded evaluator, true lowest-24 mode set, identity pairing, baselines regenerated, and the Loading wired into the 3D renderer and the Bessel disc (cached per loading).
- [ ] RESEARCH.md: study each core source and reproduce one key figure per source as a lab.
- [ ] Reorganise math_dsp as atomic -> molecular -> cell -> tissue (see below).
- [ ] Reorganise bassel.md in the same layers.

### Layered structure (agreed)

Each level is built only from the level before:
atom -> molecule -> cell -> tissue -> organ -> organ system -> organism ->
population -> ecosystem.

math_dsp:
- atom: glossary, M0, and single ideas (a sample, an arrow, a series term, one
  mode, one pole, one delay, one junction).
- molecule: first combinations (M1-M3 language; M4-M6 continuous physics;
  M7-M9 discrete pieces).
- cell: a working mechanism (M10 networks, M11 dispersion, M12 matrices,
  M13 impact).
- tissue: mechanisms cooperating in a material (M14 loss, M15 rooms, M16 modal
  comparison).
- organ: one complete result (capstones C1-C4).
- organ system: the course as a whole (index and reading paths).
- organism: the book (PDF export).
- population: the family of models the course can describe (membrane, mesh,
  modal, room).
- ecosystem: this repository with its labs, figures, audio and RESEARCH.md.

bassel.md:
- atom: bessel evaluation, one mode, one parameter, one noise generator.
- molecule: the membrane basis, the loading solver, one phasor bank.
- cell: the Synth (heads, body, kettle, wires).
- tissue: presets and the instrument as a whole.
- organ: the CLAP plugin.
- organ system: plugin + standalone + tools.
- organism: the application and its GUI.
- population: the preset family / drum types.
- ecosystem: the project plus math_dsp and RESEARCH.md.

Exposition runs top-down even though the code is tangled bottom-up (Knuth's
point): each section says what it is for and which module or paper explains the
mathematics, and comments live in the prose, not the code.

### Progress

- [x] membrane.cpp / membrane.hpp converted as the first exemplar.
- [x] bessel.cpp converted (bessel.hpp still has short API comments).
- [x] loading.cpp converted (large blocks; short one-liners remain).
- [x] synth.cpp: main explanatory blocks converted; short inline and seqlock memory-order notes remain.
- [x] presets.cpp: file and function comments converted; the per-instrument row notes remain.
- [x] plugin.cpp: architecture prose added; the main threading comments converted.
- [x] gui.cpp: shell prose added; the context guard, frame pacing and parameter-mapping notes converted.
- [x] ui.cpp: layout prose added; band-stacking and slot-layout notes converted.
- [x] display.cpp / display.hpp: fully converted (all comments moved).
- [x] render.cpp / render.hpp, plot2d_draw.cpp / plot2d_draw.hpp: prose expanded with the geometry details, every comment stripped.
- [x] All remaining comments stripped from the tangled tree; the only `//` left are inside string literals (a URL and a printf format). Seqlock, state versioning and preset notes were moved to prose first.
- [ ] Convert the remaining core chunks (bessel, loading, synth, presets).
- [ ] Convert the GUI and plugin chunks.
- [ ] Reorder math_dsp modules into the nine levels.

## Phase 20 - 4.1 first slice: second strike point (approved, done)

- [x] 20.1 `Stick 2`, `Stick 2 Pos`, `Stick 2 Angle` parameters (ids 17-19).
- [x] 20.2 Per-mode vector sum of the two excitations; magnitude sets the modal energy.
- [x] 20.3 Level zero keeps the old path bit-identical, so no baseline moved.
- [x] 20.4 Test: second stick changes the sound, stays finite and bounded.
- [x] 20.5 Second mallet drawn from the second stick's radius/azimuth.
- [x] 20.6 Per-mode angular phase in the snapshot, used by the 3D view and the Bessel disc.
- [x] 20.7 Per-stick velocity (`Stick 2 Vel`); zero velocity is bit-identical to one stick.

## Phase 21 - small leftovers (done)

- [x] 21.1 Root scan now peels multiple roots out of one sign-change bracket (2.11 residual mitigated; the step is still fixed).
- [x] 21.2 Confirmed the snare wires are already driven by both heads: the drive is the summed displacement of both banks, so no code change was needed.
- [x] 21.3 Three-row parameter panel verified at 560 px.

## Phase 22 - 2.8 beater shaping (done)

- [x] 22.1 Beater noise low-pass follows strike radius and velocity; burst decay shortens with velocity.
- [x] 22.2 All 12 preset baselines regenerated from the test output.
- [ ] 22.3 Remaining: a real contact-force model rather than gated noise.

## Phase 23 - 2.10 display calibration (done)

- [x] 23.1 Measured the loudest envelope of a full-velocity Tabla Dayan strike (0.390) and set `kDisplayReference` to it.
- [ ] 23.2 Remaining: absolute colour-scale units for the membrane.

## Future work (documented, not started)
- Two sticks on one membrane at different points.
- Eccentric loading (`load_offset`) for the bayan's pitch glide.
- Palm pressure as a real-time modulation.
- Kettle air coupling for proper timpani harmonics.

## Known gaps (deliberately not done)
- Velocity from the computer keyboard is a fixed 1.0.
- macOS / Linux GUI backends.
- MIDI learn.
