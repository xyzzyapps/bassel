# bassel — task list

Approved decisions:
- Beater stick with configurable position; head flat at rest; Bessel tab.
- CLAP instrument, C++20, ucrt64 g++ toolchain.
- GUI: raylib 5.5.0 static (GLFW + OpenGL 3.3), embedded child window via `SetParent`.
- One raylib GUI per process (raylib is process-global). Additional instances report no GUI.
- CLAP headers vendored to `third_party/clap`. Namespaces for isolation.
- Idle display shows a static reference-style mode; live animation when struck.

## Next up - 2.9 remaining (approved, design only)

- [ ] Remaining: resonant cavity with a volume parameter, modelled shell, shared losses.

After that: 2.4 (kettle resonator), then 2.5 (vessel modal body as a sibling engine).

## Phase 18 - 2.4 first slice: kettle air spring (approved, done)

- [ ] 18.7 Remaining: a bowl-volume parameter and a stability analysis of the two-way feedback.

## Phase 19 - 2.5 first slice: vessel body bank (approved, done)

- [ ] 19.6 Remaining: shell frequencies from real geometry and material.

## Approved next batch (not started)

- [x] RESEARCH.md figure reproduction: Raman, Fuchs, air coupling (Avanzini, Tiwari-Gupta), Courant stability (Bilbao), tension modulation (DAFx 2009), mode splitting (DAFx 2020), loaded membrane (Ramakrishna-Sondhi).
- [x] Eigenspectra: smooth-density mechanism reproduced in `check_smooth_loading.py` (the paper's exact profile is not).
- [x] Petthesis: its reported stroke spectra reproduced in `check_tabla_partials.py` (downloaded and text-extracted for the research only; not committed).
- [x] Deep comparisons recorded in RESEARCH.md (Tabla Dayan 0.17%/1.5% against measured multiples, eccentric Galerkin 0.76%, and the rest).
- [ ] Remaining research: a preset-by-preset tabla comparison.
- [x] Reorganise math_dsp into the nine levels: the index carries the map and the level names; the module order is kept because it is the topological order (moving files would break dependencies).
- [x] Reorganise bassel.md: the level map is in the document and the normative Requirements part moved to the end (759 lines, no tangled output changed).

### Layered structure (agreed)

Each level is built only from the level before:
atom -> molecule -> cell -> tissue -> organ -> organ system -> organism ->
population -> ecosystem.

math_dsp:
- atom: glossary and M0-M3 (language primitives).
- molecule: M4-M6 (the continuous medium).
- cell: M7-M9 (single DSP mechanisms).
- tissue: M10-M13 (systems of mechanisms, error, impact).
- organ: M14-M16 (judgement over materials and methods).
- organ system: capstones C1-C4 (complete results).
- organism: the book (PDF export).
- population: the family of models the course can describe (membrane, mesh,
  modal, room).
- ecosystem: this repository with its labs, figures, audio and RESEARCH.md.

This layering respects the module order: every level uses only earlier levels.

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

- [x] Nine-level organisation applied as the documented grouping (math_dsp index, bassel.md section). After checking the dependency order: both trees already run bottom-up (M0 to M16; core leaves to synth to GUI/plugin), so a physical reorder would break dependencies. The levels are labels over an already-correct order, not a new order.

## Future work (documented, not started)
- Resonant shell cavity with a volume parameter, and shared losses between the heads.
- Shell frequencies derived from real geometry and material.
- A contact-force mallet model.
- A stability analysis of the two-way kettle feedback.

## Known gaps (deliberately not done)
- Velocity from the computer keyboard is a fixed 1.0.
- macOS / Linux GUI backends.
- MIDI learn.

- [ ] 22.3 Remaining: a real contact-force model rather than gated noise.
- [x] 23.2 Bessel tab y axis labelled `a.u.` (4.6 fixed).
- [ ] 23.3 Remaining: absolute colour-scale units for the membrane surface.