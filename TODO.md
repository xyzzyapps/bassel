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
- [x] 9.1 Stick parameters: `stick_azimuth`, `stick_height`, `stick_tilt` (10 params total).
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

## Future work (documented, not started)
- Two sticks on one membrane at different points.
- Eccentric loading (`load_offset`) for the bayan's pitch glide.
- Palm pressure as a real-time modulation.
- Kettle air coupling for proper timpani harmonics.

## Known gaps (deliberately not done)
- Velocity from the computer keyboard is a fixed 1.0.
- macOS / Linux GUI backends.
- MIDI learn.
