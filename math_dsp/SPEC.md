# SPEC.md — Mathematics for Digital Waveguide Physical Modelling

This document is the specification for the course in this repository. It states
what the course must contain, why each piece exists, how the pieces depend on one
another, and how every claim is verified. It is written so that a future agent can
extend, audit, or rebuild the course without re-deriving the design.

---

## 1. Purpose

Build a self-contained mathematics course that takes a reader from **high-school
trigonometry and calculus** to **being able to read, implement, and debug the
mathematics of a digital waveguide physical model**, using one real doctoral thesis
as the spine.

The source thesis:

> Joel Augustus Laird, *The Physical Modelling of Drums Using Digital Waveguides*,
> PhD dissertation, Department of Electrical and Electronic Engineering,
> University of Bristol, November 2001. 187 pages. CC BY-NC-ND 4.0.
> Local copy: `247503.pdf`. Extracted text: `reference/text/`.

### 1.1 Non-goals

- Preparing for an examination. There is no grading, no timing, no exam technique.
- Exhaustive coverage of signal processing. Room acoustics, wavelets, machine
  learning, and multichannel audio are out of scope.
- Reproducing Laird's full model. The course reproduces and verifies his
  mathematical claims; the mesh lab implements the method without his rimguide and
  interfacing refinements, and says so.
- Replacing the thesis. Chapter 2 (acoustics and perception) and chapter 7's
  empirical comparisons are summarised where relevant but not taught.

### 1.2 Success criteria

A reader who finishes can:

1. Derive the 1D wave equation from Newton's second law and state d'Alembert's
   solution.
2. Explain why a sampled travelling wave is a delay line.
3. Compute a circular membrane's pattern pitches from its material properties, and
   say why a drum is inharmonic.
4. Read a transfer function, state its gain and phase delay, and design a
   first-order coefficient to hit a target gain.
5. Explain what a scattering junction does and reproduce the six-port update rule.
6. Derive a mesh's dispersion relation and explain both pitch-dependent and
   direction-dependent speed error.
7. Explain why a circulant matrix built from roots of unity rotates without loss.
8. Diagnose the three commonest physical-modelling bugs: wrong wave-speed constant,
   unaccounted filter delay, and missing edge stubs.

---

## 2. Constraints and conventions

### 2.1 The plain-word rule

This is the course's defining stylistic constraint and it must be preserved in any
extension.

> **Every formal term appears once, in the module's "Names you will meet" box, and
> never again in the body text.**

After that box, the plain word is used exclusively. The complete mapping lives in
`course/00-glossary.md`, which is normative: if a module uses a formal term in its
body, that is a defect.

The rule exists because mathematics borrows words from Latin, Greek, French, and
German, and those words hide simple ideas. "Integral" hides "area". "Eigenmode"
hides "pattern". Removing the translation layer is the pedagogical core of the
course, not a cosmetic choice.

Required substitutions (non-exhaustive; see the glossary for the full table):

| formal | plain, used in body |
|---|---|
| integral | area, "the total piled up" |
| derivative, differentiate | slot, slope |
| partial derivative | slot holding the others still |
| eigenmode, normal mode | pattern |
| nodal line / circle | still line / still ring |
| spectrum | ingredient list |
| Fourier transform | recipe finder |
| convolution | spread and add |
| impedance | stubbornness |
| dispersion | pitch-dependent speed |
| transfer function | behaviour card |
| Nyquist frequency | detail limit |
| aliasing | impostor pitch |
| window function | taper |
| interpolation | filling in between |
| z-transform | delay bookkeeping |
| pole | runaway point |
| ansatz | trial guess |
| Bessel function | drum-rim waviness |
| Gamma function | factorial, smoothed |
| truncation error | leftover tail |

### 2.2 Language constraints

- **No German, French, or Greek terminology** beyond its single appearance in a
  "Names you will meet" box.
- No emoji anywhere in the repository.
- Windows-first commands (PowerShell). Python is the only lab language.

### 2.3 Verification rule

> **No number is stated in the course unless a script in `labs/` produces it.**

Every "Numerical sanity check" section must be backed by a command that a reader can
run, and the output quoted must match actual output. This is why the thesis is
treated as a source of *claims* rather than of *facts*: the scan is corrupt in
places, and where the scan and the mathematics disagree, the mathematics wins and a
module notes the disagreement.

Known scan defects already handled:

| location | defect | resolution |
|---|---|---|
| Table 4.2, first entry | reads `1179.5` | true value 179.5 Hz, confirmed by `check_membrane_modes.py`; noted in M6, C1 |
| eq. 4.1.3–4.1.4 | partly illegible, rotated coordinates | M11 derives the relation from the junction rule instead |
| appendix B.6 | series partly garbled | M6 states it structurally and verifies with `scipy` |

---

## 3. Architecture

### 3.1 Dependency graph

```
                    M0 prerequisites
                          |
        +-----------------+-----------------+
        |                                   |
   M1 sampling                        M2 complex numbers
        |                                   |
        +----------------+------------------+
                         |
                    M3 series
                         |
   ============ PART II: continuous physics ============
                         |
                M4 multivariable calculus
                         |
                  M5 wave equation
                         |
                 M6 patterns (Bessel)  ---> C1 capstone
                         |
   ============ PART III: discrete machinery ===========
                         |
                   M7 filters  -------------+
                         |                 |
                  M8 ingredient list       |
                         |                 |
                  M9 filling in between ---+--> C2 capstone
                         |                 |
                  M10 networks             |
                         |                 |
                  M11 numerics  -----------+--> C3 capstone
                         |
                  M12 matrices
                         |
                  M13 impacts
                         |
   ============ PART IV: judgement ====================
                         |
                  M14 stiffness and loss
                         |
                  M15 rooms  ----> C4 capstone
                         |
                  M16 modal comparison
```

Hard dependencies:

- M14 requires M7 (the filter whose response is analysed) and M11 (pitch-dependent speed).
- M15 requires M10 (junctions) and M14 (loss laws); C4 requires M10, M11, M15.
- M16 requires M6 (the pattern list it synthesises) and M10/M11 (the mesh it compares
  against).

- M4 requires M0's chain rule and small-angle approximation.
- M5 requires M4's slots.
- M6 requires M5's wave equation and M3's series.
- M7 requires M2 (Euler), M3 (geometric series, quadratic), M6 (to know what is
  being damped).
- M8 requires M2 (Euler), M7 (concepts of gain).
- M9 requires M7 (the gate) and M8 (why delay matters).
- M10 requires M5 (superposition) and M7 (stubbornness as a concept).
- M11 requires M3 (leftover tail, order), M4 (differences), M10 (the junction rule).
- M12 requires M2 (roots of unity), M8 (the recipe finder).
- M13 requires M5 (Newton's second law) and M7 (stability).

Capstones: C1 after M6; C2 after M7 and M9; C3 after M10 and M11.

### 3.2 Module contract

Every module file must contain these five sections in this order:

1. **Header** — title, `Thesis anchor:` line naming the thesis sections and
   equations used.
2. **Names you will meet** — bulleted formal definitions, ending with the sentence
   "Plain words after this box: ...".
3. **The idea** — the body, in plain words, with subheadings that are sentences or
   plain phrases rather than formal names.
4. **Questions and answers** — 6 to 9 questions, each followed by its answer. No
   separated answer key; the answer follows immediately so the reader can check
   without hunting. Answers explain *why*, and where useful they connect to a later
   module.
5. **Numerical sanity check** — at least one runnable PowerShell command with its
   actual output quoted, plus a sentence interpreting what the reader should
   conclude.

Optional sixth section: **Next:** link to the following file.

Capstones follow a variant: they state inputs, prediction, calculation, comparison,
and "Do it yourself" questions, and they must reference a lab script.

### 3.3 File layout

```
math_dsp/
  README.md                       overview, how to run
  SPEC.md                         this document
  TODO.md                         build tracking, with verification status
  247503.pdf                      source thesis
  .gitignore
  course/
    index.md                      module index and reading paths
    00-glossary.md                normative plain-word mapping
    M00-prerequisites.md
    M01-sampling.md
    M02-complex.md
    M03-series.md
    M04-multivariable.md
    M05-wave.md
    M06-patterns.md
    M07-filters.md
    M08-spectra.md
    M09-delays.md
    M10-networks.md
    M11-numerics.md
    M12-matrices.md
    M13-impacts.md
    M14-stiffness.md
    M15-rooms.md
    M16-modal-comparison.md
    capstones/
      C1-membrane-pitches.md
      C2-decay.md
      C3-mesh-accuracy.md
      C4-rimguides.md
    figures/*.png                 all generated by labs/make_figures.py
    audio/*.wav                   rendered drums, plus a README
  labs/
    requirements.txt
    check_sampling.py             M1
    check_filter_gain.py          M7
    check_spectrum.py             M8
    check_click.py                M9
    check_membrane_modes.py       C1
    check_decay.py                C2
    check_dispersion.py           M11, C3
    check_mesh_modes.py           C3
    check_rimguides.py            C4
    check_interface.py            M10
    check_loss_laws.py            M14
    check_room.py                 M15
    check_modal.py                M16
    render_audio.py               audio renders
    make_figures.py               all figures
  reference/
    README.md                     provenance of the extracted text
    text/page_*.txt               one file per thesis page
    text/full.txt                 all pages concatenated
  extract.py                      one-off PDF extraction helper
```

### 3.4 Data and control flow of the labs

The labs are leaf scripts sharing no mutable state. Each:

1. Builds its mathematical object from first principles (no external data files).
2. Computes a prediction.
3. Computes a measurement.
4. Prints both plus a short reading of the comparison.

`make_figures.py` imports `check_mesh_modes` to avoid duplicating the mesh
simulation, so a figure cannot drift from the lab it illustrates. This is the only
cross-lab import and it is deliberate.

---

## 4. Module specifications

Each entry states the module's job, its thesis anchor, its key equations, and the
verification that backs it.

### M0. Prerequisites

- **Job:** checkpoint on radians, three trig identities, limits, composition,
  exponential growth, decibels. Not a lesson.
- **Anchor:** none.
- **Verification:** inline decibel arithmetic only.

### M1. From a wobble to a list of numbers

- **Job:** sampling, sample rate, detail limit, impostor pitch, band-limiting, and
  why a sampled travelling wave becomes a delay line.
- **Anchor:** §3.2, eq. 3.2.1.
- **Key result:** $y(t_n,x_m) = y^+(n-m) + y^-(n+m)$.
- **Verification:** `check_sampling.py` demonstrates that 900 Hz and 100 Hz sampled
  at 1000 Hz agree to $3\times10^{-15}$.

### M2. The complex exponential

- **Job:** complex numbers as arrows, Euler's formula, multiplication as
  length-times and angle-plus, conjugation, quadratic roots, roots of unity.
- **Anchor:** appendix B.1, B.2.
- **Verification:** unit modulus at every angle; `numpy.roots` for a filter-style
  quadratic.

### M3. Series and the leftover tail

- **Job:** geometric series and its role as the stability condition; Taylor series;
  truncation order; the symmetry trick that cancels the leading error; the
  rearranged quadratic of appendix F.2.3.
- **Anchor:** appendix B.2, F.2.3 (eq. F.40–F.47).
- **Key results:** $\sum r^k = 1/(1-r)$ for $|r|<1$; centred difference is
  $O(h^2)$; the filter quadratic's outer coefficients are equal so its roots are
  reciprocals and exactly one is stable.
- **Verification:** partial sums; truncated sine accuracy; reciprocal-root product
  equals 1.

### M4. Changing several things at once

- **Job:** slots holding others still, curviness as the second slot, the Laplacian as
  total curviness, chain rule through $S(x\pm ct)$, small-angle linearisation.
- **Anchor:** appendix C.1.
- **Key results:** force on a patch is proportional to curviness; $\sin\theta\approx
  \partial y/\partial x$ for small tilts.
- **Verification:** five-point curviness matches $-9\sin(3t)$ to $2.3\times10^{-5}$;
  sine and tangent agree to third order.

### M5. Where the wave equation comes from

- **Job:** derive $y_{tt}=c^2y_{xx}$; identify $c=\sqrt{T/\mu}$; d'Alembert's two
  shapes; superposition; clamped and free edges; stubbornness; the 3D version.
- **Anchor:** §3.1, §3.1.1, appendix C.1–C.3, §3.8.
- **Key results:** $c=\sqrt{T/\mu}$; any shape solves the equation; reflection flips
  sign at a clamped edge ($v^-=-v^+$); $R=\mu c$; $Z=\rho c$.
- **Verification:** a non-sinusoidal two-shape solution satisfies the equation to a
  relative error of $2.6\times10^{-6}$ at a well-chosen time step. The module also
  documents why a *too small* step breaks the check, which teaches the
  floating-point lesson early.

### M6. Patterns, still lines, and drum-rim waviness

- **Job:** separation of variables, eigenvalue problems, pattern labelling $(m,n)$,
  the drum-rim waviness and its crossings, the pitch formula, inharmonicity.
- **Anchor:** §4.1.1, appendix B.6, Tables 4.1 and 4.2.
- **Key result:** $f_{mn} = j_{mn}c/(2\pi r)$.
- **Verification:** C1's table, seven pitches within 0.21 percent.
- **Note:** the grade-school pitfall that $J_m(0)=0$ for $m\ge1$ is stated and
  verified, because it explains why centre strikes excite only $(0,n)$.

### M7. Filters and the delay bookkeeping

- **Job:** delay operator, behaviour card, runaway points and the unit circle, the
  treble drain, the phase-only gate, deriving gain and phase delay, designing a
  coefficient backwards from a target, and the filter-delay trap.
- **Anchor:** appendix F; §3.5; §4.1.3; §4.1.4 (eq. 4.1.18–4.1.24).
- **Key results:** $H=(1+a)/(1+az^{-1})$; $|H|=(1+a)/\sqrt{1+2a\cos\omega+a^2}$;
  design quadratic F.42; delay $=a/(1+a)$; eq. 4.1.24 solves for guide length after
  the filter's delay.
- **Verification:** `check_filter_gain.py` shows all-pass gain is unity to twelve
  decimals, the closed form matches direct evaluation to $8\times10^{-15}$, design
  round-trips exactly, and phase delay matches $(1-a)/(1+a)$.

### M8. The ingredient list

- **Job:** Fourier series, DFT and inverse, leakage, tapers, overlap, the
  pitch-over-time picture, reading decay from it, and the three honest limitations.
- **Anchor:** appendix B.5; §4.1.4; chapter 7's analysis method.
- **Verification:** `check_spectrum.py` measures a 34 dB reduction in leakage from
  tapering, and recovers a $-30.00$ dB/s decay from a picture with 0.00 percent
  error.

### M9. Filling in between

- **Job:** why whole-sample delays are not enough; linear filling-in and its treble
  cost; the phase-only gate as a lossless fractional delay; why the fractional part
  is restricted to $[0.5,1.5]$; coefficient-change clicks and the six-sample
  warm-up; where else filling-in appears in the thesis.
- **Anchor:** §3.3, §3.4, §4.1.3, appendix G.
- **Verification:** `check_click.py` shows the disturbance halving every sample and
  reaching about half a percent after six samples.

### M10. Networks of junctions

- **Job:** the two junction conditions, the sign of a leaving wave, the general
  weighted formula, the equal-stubbornness collapse to "add neighbours, double the
  average, subtract yourself", why rimguides fix edge stubbornness, the circular
  boundary problem, joining two materials, and the invented 2D stubbornness.
- **Anchor:** §3.7.1, §3.8, appendix D, §4.1.5, §6.1.
- **Key results:** $v_j = 2\sum R_iv_i^+/\sum R_i$; $N$-port equal case
  $v_j=(2/N)\sum v_i^+$; rimguide stubbornness $R(N-n)$; eq. 6.1.1 for connectors.
- **Verification:** a uniform field passes through unchanged (the essential
  losslessness test); the 4- and 6-port meshes share the same slow-wave speed.

### M11. Grids, error, and pitch-dependent speed

- **Job:** the dispersion relation from the junction rule, the $1/\sqrt{N}$ law, the
  two error types, why triangles, the honest note on the corrupt equations, the
  perceptual argument for raising the sample rate, CFL and the band edge, and the
  3D meshes.
- **Anchor:** §3.7.2, §4.1.2 (eq. 4.1.3–4.1.8), §5.1.1–5.1.2, appendix E.
- **Key result:** $2\cos\omega = (2/N)\sum\cos(k\cdot d_i)$.
- **Verification:** `check_dispersion.py` measures $1/\sqrt{N}$ for 1D, 2D square and
  2D triangular; measures a 5.4 percent direction spread for square versus 0.1
  percent for triangular.
- **Deliberate deviation:** the module derives the relation rather than quoting the
  illegible equations, and says why.

### M12. Matrices and rotation

- **Job:** matrices as recipes, circulant structure as rotational symmetry, stretch
  factors as the recipe list of the first row, rotation as roots of unity, why
  length-one means lossless, the even-count $-1$, and the edge-node caveat.
- **Anchor:** §5.2.2 (eq. 5.2.1–5.2.9), appendix B.5.
- **Verification:** energy preserved exactly; the row sums to one; repeated
  application preserves the sum while moving entries.

### M13. Impacts

- **Job:** the impulse exciter and why it is diagnostic rather than realistic; the
  felt model's force law; why the exponent matters; effective dynamic mass; the
  time-stepping loop; the contact-patch approximation Laird admits to; and the
  perceptual standard.
- **Anchor:** §6.2, §6.2.1 (eq. 6.2.1–6.2.3), §7.1.
- **Verification:** force grows as $2^{2.5}$ when compression doubles; the
  positive-part rule zeroes a negative compression; a ten-times-shorter contact
  carries ten times the high-frequency share.

### M14. Stiffness, and how a real material loses energy

- **Job:** what stiffness does to the equation, why stiff materials sharpen high notes, why
  real materials lose brightness first, whether Laird's one-knob drain gets the right loss
  shape, and where it runs out.
- **Anchor:** §3.5, §8.1.1, §8.1.2, appendix F.2.
- **Key result:** the first-order treble drain's attenuation is proportional to frequency
  squared at low frequency, so a one-knob filter reproduces the classic viscous-friction law
  without it being written down anywhere.
- **Verification:** `check_loss_laws.py` derives the drain's decay rates from the filter and
  compares with a literal square law: agreement within half a percent across seven partials,
  and exact agreement on isolated single-partial measurements.
- **Honest note:** the mixed-signal measurement is resolution-limited, not law-limited, and
  the module says so rather than quoting the poor number.

### M15. Rooms as meshes, and where the technique stops

- **Job:** the same junction rule with an absorbing boundary, the two boundary limits, how
  the Schroeder method measures a tail, and why a small mesh is not a room.
- **Anchor:** §3.7.3, §2.2.3, §2.2.4.
- **Key result:** a clamped wall ($r=-1$) and a dead wall ($r=0$) are the same code with one
  constant changed, so a drumskin and a room differ only in what the boundary does.
- **Verification:** `check_room.py` measures a monotone steepening of decay with absorption
  from $-0.027$ to $-0.076$ dB/step, and both boundary limits.
- **Deliberate refusal:** no Sabine reverberation number is quoted. The mesh is modal, not
  diffuse, so Sabine's statistical formula does not apply, and quoting a number from the
  wrong regime would be false precision. The module explains the distinction.
- **Bug found and fixed during authorship:** an early version scaled wall velocity, which is
  a clamped boundary, so the model absorbed least when asked to absorb most. The fix scales
  the reflected wave. Recorded in the module because the failure mode is instructive.

### M16. Two ways to model an instrument

- **Job:** modal synthesis as the alternative to a mesh, compared on cost and on accuracy,
  and what each method treats as given.
- **Anchor:** §2.2.4, §2.2.5, contrasted with §2.2.8.
- **Key result:** a mesh costs about 770 times more work per sample, is no more accurate on a
  circle, and is the only tractable option when the shape has no closed form.
- **Verification:** `check_modal.py` builds the same drum both ways and diagnoses the mesh's
  upper spectrum as a diametral comb (measured 350 Hz spacing against 354 Hz predicted),
  which is the artefact rimguides address.
- **Honest note:** the module explicitly rejects the naive claim that a mesh is better
  because it is more physical.

### C4. Capstone: fixing the boundary

- **Job:** implement rimguides, measure the improvement, and learn why the residual resists.
- **Verification:** `check_rimguides.py` reduces mean pitch error from 3.11 percent to 2.04
  percent, after a self-check that the wave formulation matches capstone C3's recursion on
  the fundamental.
- **Teaches:** build the self-check before the measurement; compare observables rather than
  internals; report the residual rather than the headline.

### C1. Capstone: predicting a drum's pitches

- **Job:** five inputs to seven pitches, no fitting.
- **Verification:** `check_membrane_modes.py`, maximum error 0.21 percent, residuals
  scattered around zero.
- **Teaches:** read the sign pattern of errors before their size; the difference
  between an exact ideal theory and a model of it.

### C2. Capstone: hitting a decay target

- **Job:** work backwards from $-30$ dB/s to a coefficient, then discover and fix the
  filter-delay trap.
- **Verification:** `check_decay.py` shows the naive build 1.57 percent flat, the
  corrected build 0.04 percent flat, and the measured decay within 0.06 percent of
  target; also tabulates the spread of decay rates across thirteen patterns.
- **Teaches:** account for gain and timing of every component in a loop; let the
  physics provide more than you specified.

### C3. Capstone: how accurate is a mesh?

- **Job:** isotropy of the two lattices, then a real mesh's spectrum against pure
  geometry.
- **Verification:** `check_dispersion.py` and `check_mesh_modes.py`; most patterns
  within 3 percent; near-zero strength rows explained by strike position.
- **Teaches:** distinguish resolution limits from model error; distinguish an
  unexcited pattern from a missing one; state what the implementation does *not*
  include (rimguides, interfacing).

---

## 5. Verification inventory

| script | proves | used by |
|---|---|---|
| `check_sampling.py` | impostor pitch is exact, not approximate | M1 |
| `check_filter_gain.py` | all-pass unity; low-pass design round-trip; phase delay formula | M7 |
| `check_spectrum.py` | taper reduces leakage ~34 dB; decay readable to 0.00 percent | M8 |
| `check_click.py` | coefficient-change disturbance halves per sample; ~0.5 percent after six | M9 |
| `check_membrane_modes.py` | seven pitches match Table 4.2 within 0.21 percent | M6, C1 |
| `check_decay.py` | design chain hits $-30$ dB/s within 0.06 percent; delay trap reproduced | M7, C2 |
| `check_dispersion.py` | $1/\sqrt{N}$ law; 5.4 percent vs 0.1 percent direction spread | M11, C3 |
| `check_mesh_modes.py` | mesh reproduces membrane patterns within 3 percent | C3 |
| `check_rimguides.py` | rimguides cut error 3.11 to 2.04 percent; wave form matches C3 | C4 |
| `check_interface.py` | junction rule matches the two-media formula to 0.0000 | M10 |
| `check_loss_laws.py` | treble drain equals the square law within half a percent | M14 |
| `check_room.py` | one rule as drum and room; monotone decay with absorption | M15 |
| `check_modal.py` | 770-fold cost; mesh comb diagnosed as diametral | M16 |
| `render_audio.py` | three audible drums; filter-delay shift quantified | audio |
| `make_figures.py` | every figure, from the same mathematics | all |

All scripts must run under the project virtual environment with only `numpy`,
`scipy`, and `matplotlib`. No network access, no data files, no randomness that
affects reported numbers (the one random draw is a seed-free smoke test whose
conclusion does not depend on the value).

---

## 6. Style guide for future work

### 6.1 Prose

- Short paragraphs. One idea each.
- Prefer concrete numbers to adjectives. "5.4 percent" not "significant".
- State the mechanism, then the consequence. "Because the gain falls with
  frequency, high patterns die first."
- Name the failure mode, not just the success. Every module that introduces a
  technique also says what goes wrong without it.
- No hedging without a reason. "Most patterns land within 3 percent" is a claim with
  evidence; "results are generally good" is not allowed.

### 6.2 Mathematics

- Display equations for anything the reader must follow step by step; inline for
  quantities that are merely named.
- Every displayed equation that comes from the thesis carries its number in prose
  nearby, so a reader can check the original.
- Prefer deriving to quoting. Where the source is corrupt or unclear, derive and say
  so.
- Sanity-check boxes are mandatory on any equation with a limiting case
  (e.g. $\omega=0$, $\omega=\pi$, $h\to0$).

### 6.3 Figures

- All figures are generated by `make_figures.py`. Never commit a hand-drawn figure.
- A figure that hides the effect it illustrates is a bug. The isotropy figure sets
  an explicitly zoomed radial axis for this reason and says so in its caption.
- Captions state what to look for, not just what is shown.

### 6.4 Questions

- Six to nine per module.
- Answers explain reasoning and, where possible, connect forward.
- At least one question per module should be a diagnostic ("the model sounds wrong,
  what do you check"), because debugging is the transferable skill.

### 6.5 Extending the course

If adding a module:

1. Add it to §3.1's graph and §3.3's file list in this document.
2. Add a `check_*.py` if it makes any quantitative claim.
3. Add a row to §5.
4. Update `TODO.md` and `README.md`'s table.
5. Preserve the plain-word rule; add any new formal term to `course/00-glossary.md`
   first.

Natural extensions, in order of value:

- **Rimguides implemented.** The single biggest gap between this course's C3 and
  Laird's actual model. Would need a lab comparing pitches with and without.
- **2D–3D interfacing.** §6.1's stubbornness matching, with a measured reflection
  coefficient.
- **Stiffness and frequency-dependent loss.** §8.1's future work; would reuse M7's
  filter machinery at higher order.
- **A room-acoustics module.** Same mesh mathematics, different boundary
  conditions; the thesis touches this in §3.7.3.
- **Modal synthesis comparison.** §2.2.4's alternative approach, which would let a
  reader compare two philosophies.

---

## 7. Known limitations

1. **The course verifies Laird's mathematics, not his model's accuracy.** C1
   confirms the ideal membrane formula; C3 confirms the mesh method. Neither
   confirms that Laird's full kettledrum sounds like a kettledrum.
2. **The mesh lab omits rimguides and interfacing.** Its 3 percent error is
   therefore larger than Laird's, and C3 says so explicitly rather than implying the
   method's limit.
3. **Chapter 2 is summarised, not taught.** Acoustics, perception, and the survey of
   modelling techniques (finite element, ray tracing, modal) are referenced where a
   module needs them but not developed.
4. **The extracted text is a scan.** Searching `reference/text/` is useful but
   equations are unreliable; the modules treat the PDF as a source of claims to
   check.
5. **No audio output.** The course is mathematical. Nothing here produces a WAV
   file, though every piece needed to do so is present and C3's closing section
   suggests it as the next step.
6. **Python 3.14 / numpy 2.5 / scipy 1.18** is what the verification ran on.
   Earlier versions should work; the APIs used are long-standing.

---

## 8. Provenance

- **Source retrieval.** The URL given by the user returned 403 to direct fetches.
  The file was retrieved from the University of Bristol Pure mirror path
  `/ws/portalfiles/portal/34486074/247503.pdf`. The `247503.pdf` in this repository
  is that file, unmodified.
- **Text extraction.** `extract.py` uses `pypdf` to write one text file per page
  plus a concatenation. See `reference/README.md`.
- **Licence.** The thesis is CC BY-NC-ND 4.0. This course quotes it for study and
  criticism, re-derives its mathematics rather than reproducing its text, and does
  not redistribute modified versions of it.
- **Numerical verification.** All figures and tables in the course were produced or
  confirmed on the dates of authorship using the scripts in `labs/`, on Windows with
  PowerShell, Python 3.14.4, numpy 2.5.5, scipy 1.18.1.

---

## 9. PDF export

The repository also ships a single-file rendering of the course,
`math_dsp_course.pdf`. It is a build product, but it is tracked so a reader can
open the book without running the toolchain.

### 9.1 Scope

Included, in reading order: the repository README, the course index, the glossary,
M0 through M16, and capstones C1 through C4 in the positions assigned by the index.
All thirteen generated figures are embedded. Excluded: lab source code, the
187-page OCR text corpus, the WAV files, and the source thesis (it is already a
PDF, and is licensed CC BY-NC-ND 4.0).

### 9.2 Architecture

```
Markdown sources (README + course/**)
        |
        |  pdf_build/build_pdf.py: reading order, stable anchors,
        |  .md link repair
        v
book.md  --pandoc (MathML, embedded CSS/images, TOC)-->  book.html
        |                                                     |
        |                                         headless Edge --print-to-pdf
        v                                                     v
cover.pdf  <-- cover.png                                  book.pdf
title.pdf  <-- front-matter credits (isolated in build script)
        |                                                     |
        +-------------------- pypdf merge ---------------------+
                                |
                    page numbers + heading bookmarks
                                v
                     math_dsp_course.pdf
```

Front-matter credits are defined only inside `pdf_build/build_pdf.py` and appear
on exactly one page. They are deliberately absent from every course markdown file
and from the project documentation.

### 9.3 Determinism and verification

The build needs pandoc 3.10, Microsoft Edge, and a Python virtualenv containing
`reportlab`, `pypdf` and `Pillow`. Images and CSS are embedded in the HTML, so the
Edge rendering step has no external resource dependencies.

`build_pdf.py` asserts, on every build:

- the author and "made with" credits each occur exactly once, on the title page;
- at least eleven images are embedded (thirteen course figures plus the cover);
- the finished PDF contains a table of contents and bookmarks.

Manual QA also checks representative pages for math (including `pmatrix`),
figures, page numbers, and internal links.