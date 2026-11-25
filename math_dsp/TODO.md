# TODO.md

Build tracking for the course. Status meanings:

- **done** — written and verified
- **verified** — a lab script confirms every quantitative claim
- **open** — not started

---

## Phase 0: sourcing

- [x] Retrieve the thesis (403 on the direct link; recovered via the Pure mirror)
- [x] Identify the document from its content streams
- [x] Extract all 187 pages of text to `reference/text/`
- [x] Audit which mathematics the thesis actually requires
- [x] Search for comparable public material (Smith PASP, Bilbao, Downey, Chalmers)
- [x] Get user approval on scope, depth, format

## Phase 1: verification infrastructure

- [x] Create `.venv` with numpy, scipy, matplotlib
- [x] `check_sampling.py` — impostor pitch
- [x] `check_filter_gain.py` — unity gain, design round-trip, phase delay
- [x] `check_spectrum.py` — taper leakage, decay from picture
- [x] `check_click.py` — coefficient-change transient duration
- [x] `check_membrane_modes.py` — Table 4.2
- [x] `check_decay.py` — decay target and the filter-delay trap
- [x] `check_dispersion.py` — isotropy and the $1/\sqrt{N}$ law
- [x] `check_mesh_modes.py` — full mesh against pure geometry
- [x] `make_figures.py` — eleven figures

## Phase 2: front matter

- [x] `README.md`
- [x] `SPEC.md`
- [x] `TODO.md`
- [x] `course/00-glossary.md`
- [x] `reference/README.md`
- [x] `.gitignore`

## Phase 3: Part I

- [x] `M00-prerequisites.md`
- [x] `M01-sampling.md`
- [x] `M02-complex.md`
- [x] `M03-series.md`

## Phase 4: Part II

- [x] `M04-multivariable.md`
- [x] `M05-wave.md`
- [x] `M06-patterns.md`

## Phase 5: Part III

- [x] `M07-filters.md`
- [x] `M08-spectra.md`
- [x] `M09-delays.md`
- [x] `M10-networks.md`
- [x] `M11-numerics.md`
- [x] `M12-matrices.md`
- [x] `M13-impacts.md`

## Phase 6: capstones

- [x] `C1-membrane-pitches.md`
- [x] `C2-decay.md`
- [x] `C3-mesh-accuracy.md`

## Phase 7: figures embedded

- [x] M1 impostor pitch
- [x] M2 arrows
- [x] M5 two shapes
- [x] M6 patterns
- [x] M6 waviness and pitch ratios
- [x] M7 filter responses
- [x] M8 taper and decay
- [x] M11 isotropy (with zoomed axis, because the effect was invisible otherwise)
- [x] M11 dispersion curve
- [x] C2 decay ordering
- [x] C3 mesh spectrum

## Phase 8: final checks

- [x] Every inline command run and its real output quoted
- [x] Every lab run to completion
- [x] Figures visually inspected and captions written
- [x] Plain-word rule audited across body text
- [x] No emoji
- [x] No German, French, or Greek terminology outside the "Names you will meet" boxes

---

## Fixes applied during verification

These are recorded because they are the kind of error the verification rule is
designed to catch.

1. **1D mesh dispersion used the 4-port formula.** The first draft of
   `check_dispersion.py` treated a line as a square mesh. Corrected: the port count
   is now a parameter, and the 1D case uses two ports.
2. **Triangular mesh used the wrong port relation.** The draft evaluated a 6-port
   junction with the 4-port expression, producing negative speeds. Corrected by
   deriving the general relation for $N$ ports.
3. **Decay measurement read the wrong slope.** An impulse response is smeared by the
   filter's own transient, so the first draft's envelope fit was meaningless. Fixed
   by driving the loop with a tone and using quadrature detection.
4. **The decay design ignored the filter's delay.** Reproduced deliberately, then
   fixed with eq. 4.1.24, and became the centrepiece of C2.
5. **Mesh-mode peaks were matched to the wrong predictions.** The first draft sorted
   measured peaks and compared them positionally, and omitted the mesh's own wave
   speed. Fixed by searching a window around each prediction and including
   $c = 1/\sqrt{2}$.
6. **The M5 recurrence check used a time step too small to be accurate.** Floating
   point cancellation made it fail. Fixed, and the failure mode documented in the
   module as a lesson.
7. **The isotropy figure hid its own effect.** A 5 percent variation is invisible on
   a 0-to-0.7 radial scale. Fixed with an explicitly zoomed axis and a caption that
   says so.
8. **The click demonstration used an impulse instead of a sustained tone.** Fixed
   with a proper differential measurement in `check_click.py`.
9. **M13's force constants produced values below display precision.** Fixed by
   choosing a stiffness of realistic magnitude and widening the compression range.

---

## Phase 9: pending work, completed

All six optional extensions were implemented and verified.

- [x] Render audio from the mesh, three drums — `labs/render_audio.py`, `course/audio/`
- [x] Implement rimguides and measure the improvement — `labs/check_rimguides.py`, C4
- [x] 2D-3D interfacing, with a measured reflection coefficient — `labs/check_interface.py`
- [x] Stiffness and frequency-dependent loss module — `course/M14-stiffness.md`
- [x] Room-acoustics module, mesh with different boundaries — `course/M15-rooms.md`
- [x] Modal-synthesis comparison module — `course/M16-modal-comparison.md`

### What each produced

| extension | lab | headline result |
|---|---|---|
| rimguides | `check_rimguides.py` | mean pitch error 3.11 to 2.04 percent |
| interfacing | `check_interface.py` | measured reflection matches the formula to 0.0000 |
| loss laws | `check_loss_laws.py` | a one-knob drain equals the square law within 0.5 percent |
| rooms | `check_room.py` | clamped and anechoic are one constant apart; modal limit documented |
| modal comparison | `check_modal.py` | mesh costs 770x; comb diagnosed as diametral |
| audio | `render_audio.py` | three 4-second drums; undamped pitch within 1 percent |

### Bugs found while building these

Recorded because they are exactly what the verification rule is for.

1. **Rimguide stub in a velocity recursion diverges.** Adding a delayed inverted term to the
   second-order recursion broke stability for any stub longer than one sample, growing past
   `1e250`. Fixed by using wave variables, where every junction is a passive average.
2. **Sample-for-sample comparison of two equivalent formulations.** The wave form and the
   recursion encode initial state differently, so their transients can never match. Fixed by
   comparing measured pitches, which is the observable that matters.
3. **Reading and writing the wave array in one pass.** Arrivals came from the current step
   instead of the previous one, turning a second-order scheme into a different one. Fixed by
   double-buffering.
4. **Stale `__main__` guard.** An edit removed the entry point, so the script ran silently and
   produced no output. Caught because the output was empty rather than wrong.
5. **Invented loss law.** The first version of the loss comparison used a curve I made up
   rather than derived from the filter. Fixed by solving the filter's actual design quadratic,
   which then revealed that a first-order drain *is* the square law at low frequency, a better
   finding than the invented version would have produced.
6. **Figure hid its own effect (rooms).** A cumulative energy integral can only grow, so it
   made an anechoic room look like a ringing one. Fixed by plotting per-step energy.
7. **Wall absorption applied to the wrong thing.** Scaling wall velocity is a clamped
   boundary, so the model absorbed least when asked to absorb most. Fixed by scaling the
   reflected wave, and additionally attenuating waves leaving the wall toward the interior.
8. **Modal comparison claimed pitches agreed when they did not.** The mesh's upper peaks were
   a diametral comb, not membrane partials. Fixed by diagnosing the comb and stating that the
   mesh is *worse* than the formula on a circle.

## Open items

### PDF export (front matter supplied by the user)

- [x] Build `math_dsp_course.pdf`: full course in reading order, typeset math, figures, TOC and bookmarks
- [x] Use `cover.png` as the full-bleed first page
- [x] Add a front-matter title page with the user-supplied credits; the author name must appear nowhere else
- [x] Verify page count, math rendering, figures, links, and single occurrence of the author name

None required. Optional further work:

- [ ] Fractional (non-integer) rimguide lengths, using module 9's phase-only gate, to close
      the remaining gap in C4
- [ ] Compensate the render's filter delay so the damped drum clears its 20 percent shift
- [ ] Frequency-dependent wall absorption in the room model
- [ ] Three-dimensional room mesh, to test whether the modal limit moves as expected