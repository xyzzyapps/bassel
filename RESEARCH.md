# RESEARCH.md - primary sources for the drum model

Purpose: a curated list of theses, papers and books that explain the physics
bassel implements, ordered by how directly each one maps to code. Every entry
says what it covers and what to check against our implementation. Summaries
only: nothing here is copied from the sources.

## Core sources (start here)

### 1. Avanzini and Marogna, "A modular physically based approach to the sound
synthesis of membrane percussion instruments", IEEE Trans. Audio, Speech and
Language Processing, 2010.

Covers exactly three things we now have: tension modulation in a struck
circular membrane, **coupling between two membranes through enclosed air** in
two-headed percussion, and **string-membrane coupling** (the snare wires).
Check against bassel:
- our `Coupling` is a direct symmetric modal exchange, not an air-compliance
  coupling; the enclosed-air model would replace it with a shared pressure
  state (see `Kettle` for the same idea).
- our `Wires` is band-passed noise gated by the head envelope; theirs is a
  string-membrane system with its own modes and stick-slip.
- our `PitchDrop` is a fixed exponential bend, not tension modulation driven by
  displacement.

### 2. Tiwari and Gupta, "Effects of air loading on the acoustics of an Indian
musical drum", Journal of the Acoustical Society of America, 2017.

Solves the coupled membrane-plus-cavity boundary value problem for the tabla.
Reports that air loading improves harmonicity and lengthens the decay of the
musically important modes. Check against bassel:
- the kettle coupling should be two-way and depend on cavity volume; ours is a
  spring plus a one-way Helmholtz radiator (`LIMITATIONS.md` 2.4).
- their evidence is that air loading raises harmonicity - a measurable
  property our `Kettle` can be tested against with a spectrum lab.

### 3. "The eigenspectra of Indian musical drums", arXiv:0809.1320 (2008).

Fourier-Chebyshev solver for a circular membrane with **smoothly varying**
density, and it explicitly treats the **eccentric** loading of the bayan.
Check against bassel:
- our solver uses a uniform patch with a step (`LIMITATIONS.md` 2.6); compare
  our ratios with their smooth profile for the dayan.
- eccentric loading is `LIMITATIONS.md` 2.3 and is the bayan's signature.

### 4. Petthesis, "The Electronic Tabla", Princeton Sound Lab (thesis).

Modal analysis of tabla recordings and a physical model. Check against bassel:
our preset partial ratios and the `phase_sign` story can be compared with its
measured mode data.

### 5. Ramakrishna and Sondhi, "Vibrations of Indian musical drums regarded as
composite membranes", JASA 1954.

The classic analytic treatment of a loaded head. Check: our stepped-density
eigenvalue condition is the same problem; their ratios are a good independent
check for `test_loading`.

### 6. C. V. Raman, "The Indian musical drums", Proc. Indian Acad. Sci., 1920 and
1934.

The original observation that the syahi makes the partials harmonic. It is the
physical target our tabla presets aim at.

### 7. DAFx 2009, paper 77, "Physically-based synthesis of nonlinear circular
membranes".

Modal synthesis with a tension term that depends on displacement. Check: this
is the principled version of `PitchDrop` and would make loud strikes brighter
and pitch-gliding in the physical way.

### 8. DAFx 2020, paper 66, "Advanced Fourier decomposition for realistic drum
synthesis".

Notes that uneven tuning splits degenerate modes and that a shell or second
membrane couples into the spectrum. Check: our degenerate `(n,m)` pairs share
one frequency and one decay; a real head splits them, which is easy to hear.

### 9. Bilbao, *Numerical Sound Synthesis* (Wiley, 2009).

Finite-difference and modal methods, CFL conditions, stability proofs. This is
the reference for `LIMITATIONS.md` 2.11 and for any mesh work in `math_dsp`
(C3, M11).

### 10. Rossing and Fletcher, *The Physics of Musical Instruments* (Springer).

General reference for membranes, shells, air cavities and snare mechanisms.
Use for boundary conditions and for the kettle Helmholtz formula.

### 11. Morse and Ingard, *Theoretical Acoustics* (Princeton).

Bessel functions, circular-membrane modes, and the impedance of a cavity. The
mathematical backing for `membrane.cpp` and `kettle` in `synth.cpp`.

### 12. Fuchs, "Modelling of Drums" (lecture notes).

A short pedagogical derivation of the circular membrane and its modes. Good
for the `math_dsp` style: same material, worked step by step.

## Accuracy checklist for bassel

Derived from the list above, in the order I would verify:

1. **Loaded ratios.** Compare `loaded_partial_ratios` output for the tabla
   presets with Ramakrishna-Sondhi and the eigenspectra paper. If we are off,
   the step is the suspect (2.6).
2. **Smooth versus stepped density.** Re-run the solver with a few concentric
   steps approximating a smooth profile; the ratio table should converge as the
   steps increase.
3. **Air coupling.** Add a shared pressure state between the two heads (or the
   kettle) and check that the modal frequencies split in the direction
   Tiwari-Gupta report.
4. **Eccentric loading.** Even a coarse 2D grid solve for the bayan would tell
   us whether the concentric approximation keeps the right ordering.
5. **Snare.** Compare a noise-gated wire model with a small string-membrane
   model on a spectrum; the noise should be excited by the head's velocity, not
   its displacement.
6. **Degenerate splitting.** Perturb each `(n,m)` pair's frequency slightly and
   check the decay envelope against a real recording if one is available.

## Layout and documentation

What the sources say about organising a bottom-up document, and how it is
applied here.

- **Knuth, *Literate Programming*.** A program is a web, not a tree: present
  simple parts and their relationships in the order that is clearest, even if
  that order is not the order a compiler sees. Code can be built bottom-up
  while the explanation runs top-down.
- **pqnelson, "What even is literate programming?".** In chapter N, rely on
  everything from earlier chapters and nothing from later ones; keep
  dependencies acyclic; explain the big picture before the code that needs it;
  edit relentlessly.
- **General documentation practice.** Hierarchical headings, progressive
  disclosure (overview, then concepts, then details, then advanced material,
  then reference), and no orphan sections.

Applied to this project, the hierarchy is:

    atom -> molecule -> cell -> tissue -> organ -> organ system -> organism
         -> population -> ecosystem

Each level is composed only of the previous one. For `math_dsp`, atoms are the
glossary and single ideas, molecules are first combinations, cells are working
mechanisms, tissues cooperate in a material, an organ is one capstone result,
the organ system is the course, the organism is the book, the population is the
family of models it can describe, and the ecosystem is this repository with its
labs and this file. For `bassel.md`, atoms are the Bessel evaluation and a
single mode, the cell is the `Synth`, tissues are presets, the organ is the
plugin, and the ecosystem is the project plus `math_dsp` and this file.

Two readability rules follow: every code chunk is preceded by a section that
says what it does and which `math_dsp` module or paper explains it, and code
comments move into that prose (the code keeps only what markdown cannot say,
such as a one-line warning next to a trap).

## Eccentric loading: chosen method

The off-centre patch breaks separability, so the analytic radial solver cannot
represent it. The cheapest correct route, given the existing basis, is a
Galerkin projection:

1. Basis: the 24 unloaded modes `phi_i = J_ni(j_i r) cos(n_i phi)`.
2. Stiffness is diagonal in this basis: `K_ii = j_i^2 * N_i`, where `N_i` is the
   unloaded norm integral.
3. Mass matrix: `M = diag(N) + (sigma - 1) * P`, where `P_ij` integrates
   `phi_i phi_j` over the offset patch disc (patch-local polar grid, skipping
   points outside the head).
4. Solve `K v = lambda M v` by Cholesky `M = L L^T`, forming
   `A = L^-1 K L^-T`, and a cyclic Jacobi eigendecomposition (24x24).
5. Partial ratios are `sqrt(lambda_i / lambda_0)`.

Acceptance: at offset zero the Galerkin ratios must agree with the analytic
composite solver (that is the correctness proof), and at non-zero offset the
degenerate pairs must split. Palm pressure is already modelled as a global
decaying pitch bend; the eccentric solve would make it local.

## Per-source study notes

First pass, from the sources' abstracts and our own model. "Reproduce" means the
figure still to be rebuilt as a lab.

| source | what it says | what bassel does | next check |
|---|---|---|---|
| Avanzini and Marogna | two heads couple through enclosed air; snare is string-membrane; tension modulates with amplitude | quasi-static air stiffness plus a lumped exchange; noise wires; a global pressure bend | reproduced the air mode-splitting mechanism in `check_air_coupling.py`; the wire spectrum and tension modulation are still open |
| Tiwari and Gupta | air loading improves harmonicity and lengthens important modes | kettle spring plus two-way Helmholtz with attenuated feedback | partly reproduced: the air splitting is shown in `check_air_coupling.py`; the harmonicity/decay sweep of `Kettle` is still open |
| Eigenspectra paper | smooth density, eccentric bayan | stepped density; eccentric Galerkin solver | reproduced the smooth-density mechanism in `check_smooth_loading.py` (ratios move toward harmonic as the transition sharpens); their exact profile is not reproduced |
| Petthesis | measured tabla modal data | 13 presets, 24 modes | reproduced its harmonicity analysis in `check_tabla_partials.py` (measured peaks within 0.15% of whole multiples); a preset-by-preset comparison is still open |
| Ramakrishna and Sondhi | analytic composite membrane | stepped-density ODE solver | reproduced independently in `check_loaded_membrane.py` using Y_n matching (low ratios collapse to 1:2:3), cross-checking the C++ solver |
| Raman | the loaded head's partials become harmonic | the acoustic target of the tabla presets | reproduced: `test_presets` checks the second partial near 2x |
| DAFx 2009 (nonlinear circular membranes) | tension modulation at large amplitude | fixed exponential `PitchDrop` plus `Pressure` | reproduced the Duffing pitch shift in `check_tension_modulation.py` (within 0.02% of theory); bassel still uses a fixed bend rather than displacement-driven tension |
| DAFx 2020 (Fourier drum decomposition) | uneven tuning splits degenerate modes; a shell couples in | one frequency per (n, m), no splitting | reproduced the beating of a split pair in `check_mode_splitting.py` (loudness beats exactly at the split); bassel still does not split its degenerate pairs |
| Bilbao | numerical stability of discrete schemes | explicit kicks with empirically attenuated feedback | reproduced the Courant bound in `check_cfl.py`; the kettle/shell bound is still to derive |
| Rossing and Fletcher | membranes, shells, cavities, snares | the models above | reference for formulas; no figure to reproduce |
| Morse and Ingard | Bessel modes, cavity impedance | `membrane.cpp`, kettle | reference for formulas; no figure to reproduce |
| Fuchs | pedagogical membrane derivation | `math_dsp` M6 | reproduced: `check_membrane_modes` computes the mode table |

## Comparison results so far

What has been measured against a source, and what has not.

| comparison | result |
|---|---|
| Tabla Dayan partials vs Petthesis measured multiples | first three: 1.000, 1.9965, 3.045 against 1, 2, 3 - errors 0.17% and 1.5% |
| Eccentric Galerkin vs the analytic concentric solver | 0.76% mean on the first five partials at zero offset |
| Smooth density vs stepped patch | same direction (ratios move toward harmonic); no exact profile comparison |
| Two-head air coupling | the antisymmetric mode is unmoved, the symmetric one rises; matches the reported mechanism |
| 1D wave scheme vs the Courant bound | bounded at mu <= 1, diverged above it |
| Duffing pitch shift vs theory | within 0.02% |
| Split-pair beating | exact measurement of the split frequency |
| Loaded membrane via Y_n vs the stepped solver | harmonic collapse reproduced independently |

Still not compared numerically: a preset-by-preset tabla table (only Dayan's
first three partials are checked), the eccentric truncation error off centre,
and the kettle's two-way coupling against a measured timpani spectrum.

## Method

For each source: derive or reproduce one key figure with a lab script under
`math_dsp/labs/` (same rule as the course: no number without a script), then
compare with bassel's output. Record the result in this file and, when a
discrepancy is found, in `LIMITATIONS.md`.
