# bassel — task list

Approved decisions:
- CLAP instrument, C11, ucrt64 gcc (MinGW) toolchain.
- GUI: raylib 5.5.0 static (GLFW + OpenGL 3.3), embedded child window via `SetParent`.
- One raylib GUI per process (raylib is process-global). Additional instances report no GUI.
- CLAP headers vendored to `third_party/clap`.

## Phase 0 — feasibility probes  (results: docs/probes.md)
- [x] P0.1 Compile+link raylib with ucrt64 gcc. BLOCKED by import-lib GLFW; solved with generated IAT shim.
- [x] P0.2 `InitWindow(hidden) -> GetWindowHandle -> SetParent(child)` embed + resize verified.
- [x] P0.4 `TakeScreenshot` unusable; use `LoadImageFromScreen` + `ExportImage`.
- [ ] P0.3 Verify CLAP DLL exports only `clap_entry` with ucrt64 gcc.
- [x] P0.5 Record process-global single-GUI constraint.

## Phase 0b — new work discovered during probes (needs approval)
- [ ] P0b.1 CMake-time step that copies CLAP headers, and generates
      `build/gen/shim_glfw_iat.c` from `nm libraylib.a` (73 `__imp_glfw*` slots).
- [ ] P0b.2 `gui/platform.h` opaque-handle boundary enforcing the
      raylib/windows.h translation-unit split.
- [ ] P0b.3 Vendor `libraylib.a`, `libglfw3.a`, `raylib.h`, `rlgl.h`, `raymath.h`,
      `GLFW/` headers under `third_party/` so the build is self-contained and
      does not read outside the working directory.

## Phase 1 — scaffolding
- [ ] 1.1 Vendor CLAP headers (MIT) into `third_party/clap/include/clap`.
- [ ] 1.2 `CMakeLists.txt`: `bassel` shared lib named `bassel.clap`, `bassel_host`, `bassel_standalone`, `render_wav`, `bassel_tests`.
- [ ] 1.3 `SPEC.md` skeleton, `README.md`, `.gitignore`, `git init`.

## Phase 2 — core (leaf functions, no OS/GL)
- [ ] 2.1 `log.c`: levels, timestamped file log (`BASSEL_LOG_FILE`, default `%TEMP%\bassel.log`), OutputDebugString mirror.
- [ ] 2.2 `bessel.c`: `J_n(x)` via series + recurrence, zero finder `j(n,m)`, memo table.
- [ ] 2.3 `membrane.c`: mesh generator (radial x angular grid), vertex positions/normals/colormap for a modal superposition.
- [ ] 2.4 `synth.c`: modal bank (rotating phasor per mode), strike excitation weighted by `J_n(j_nm r_s)cos(n phi_s)`, per-mode decay, pitch-drop env, DC block, tanh safety.
- [ ] 2.5 `params.c`: param table with ranges/text mapping, note-name formatting, value<->normalized.
- [ ] 2.6 `snapshot.c`: seqlock snapshot of mode amplitudes/energy/strike for the GUI.

## Phase 3 — plugin
- [ ] 3.1 `plugin.c`: descriptor, factory, init/destroy/activate/process/reset, stem export.
- [ ] 3.2 params extension (`clap_plugin_params`), PARAM_VALUE event handling.
- [ ] 3.3 audio ports (0 in, 1 stereo out), note ports (clap dialect), latency.
- [ ] 3.4 state extension (versioned blob: params + view settings).
- [ ] 3.5 GUI extension + timer support; process-global single-GUI guard; embed/floating.

## Phase 4 — GUI (raylib)
- [ ] 4.1 `gui.c`: hidden GLFW window, `SetParent` embed, floating mode, DPI/size, vsync, teardown order.
- [ ] 4.2 `render.c`: 3D surface with diverging blue/white/pink colormap, black wireframe, lit shading, MATLAB-style axes box + ticks + labels, orthographic-ish camera matching reference.
- [ ] 4.3 camera orbit/zoom/pan + reset.
- [ ] 4.4 widgets: rotary knob, slider, hit-testing state machine, text labels via raylib font.
- [ ] 4.5 main-thread frame loop (timer callback -> render one frame), FPS/frame-time logging.

## Phase 5 — tools
- [ ] 5.1 `tools/host.c`: headless CLAP loader; list params, strike a note, dump stats/NaN scan.
- [ ] 5.2 `tools/standalone.c`: same GUI in a normal window; `--shot out.png` screenshot for visual diff.
- [ ] 5.3 `tools/render_wav.c`: offline render to WAV (note + velocity + duration).

## Phase 6 — tests
- [ ] 6.1 Bessel zeros vs 2.4048, 3.8317, 5.1356, 5.5201, 8.6537 (tolerance 1e-6).
- [ ] 6.2 `J_n` vs closed forms at sampled points; symmetry/normalization checks.
- [ ] 6.3 Mesh: vertex counts, normals unit length, rim displacement zero.
- [ ] 6.4 Synth: 10 s stability, no NaN/inf, peak bounded, silence after 30 s.
- [ ] 6.5 Tuning: DFT peak of rendered note within 5 cents of target; note-name text round-trip.
- [ ] 6.6 Snapshot: GUI sees monotonic energy decay, seqlock torn-read check under stress.

## Phase 7 — docs & verification
- [ ] 7.1 `SPEC.md` with architecture diagrams, DSP math, GUI contract, params.
- [ ] 7.2 `README.md` build/run/install instructions.
- [ ] 7.3 Screenshot in `docs/` compared against reference image.
- [ ] 7.4 Format + warnings clean (`-Wall -Wextra`), run tests.
- [ ] 7.5 Git commit.