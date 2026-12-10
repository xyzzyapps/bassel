# The course

Seventeen modules and four capstones, in order. Read them sequentially; Part III
assumes Parts I and II, and each capstone assumes everything before it.

Start with the [glossary](00-glossary.md) if you want to know why the course uses
plain words, then the [checkpoint](M00-prerequisites.md).

## The nine levels

The course is built in layers, each made only of the one before. The names are
borrowed from biology to keep the direction clear.

| level | what it means here | in this course |
|---|---|---|
| **atom** | one idea, nothing assumed | glossary, M0-M3 - a sample, an arrow, a series term |
| **molecule** | atoms combined into a medium | M4-M6 - slots, the wave equation, membrane patterns |
| **cell** | one mechanism that does a job | M7-M9 - a filter, an ingredient list, a fractional delay |
| **tissue** | cells cooperating in a system | M10-M13 - junctions, grids, matrices, impacts |
| **organ** | judgement over a material | M14-M16 - loss, rooms, comparing methods |
| **organ system** | complete results working together | capstones C1-C4, and the reading paths below |
| **organism** | the finished book | `math_dsp_course.pdf` |
| **population** | the family it belongs to | the models the course can describe: membrane, mesh, modal, room |
| **ecosystem** | where it lives | this repository: labs, figures, audio, and the instrument code in `bassel/` |

---

## Part I. The language - atoms and molecules (M0-M3)

How a continuous sound becomes a list of numbers, and the two pieces of algebra
everything else speaks.

| | module | what it gives you |
|---|---|---|
| **M0** | [What you need before module 1](M00-prerequisites.md) | radians, three identities, limits, composition, decibels. A checkpoint, not a lesson. |
| **M1** | [From a wobble to a list of numbers](M01-sampling.md) | sampling, the detail limit, impostor pitch, and why a sampled travelling wave is a delay line |
| **M2** | [The complex exponential](M02-complex.md) | arrows, Euler's formula, multiplication as turn-and-scale, roots of unity |
| **M3** | [Series and the leftover tail](M03-series.md) | why feedback loops settle or explode, Taylor series, approximation order, the symmetry that cancels error |

## Part II. The continuous physics - molecules (M4-M6)

How a stretched sheet obeys an equation you can derive yourself, and why a
circular drum has the pitches it has.

| | module | what it gives you |
|---|---|---|
| **M4** | [Changing several things at once](M04-multivariable.md) | slots holding others still, curviness, total curviness, small-angle linearisation |
| **M5** | [Where the wave equation comes from](M05-wave.md) | the derivation from Newton's second law, d'Alembert's two shapes, boundaries, stubbornness |
| **M6** | [Patterns, still lines, and drum-rim waviness](M06-patterns.md) | separation of variables, the pitch formula, and why drums are inharmonic |

Then: [**C1. Predicting a drum's pitches**](capstones/C1-membrane-pitches.md) —
seven pitches from five inputs, no fitting, agreement to 0.2 percent.

## Part III. The discrete machinery - cells and tissues (M7-M16)

How to turn that physics into arithmetic a computer can run at twenty-two thousand
steps per second, and what goes wrong when you do.

| | module | what it gives you |
|---|---|---|
| **M7** | [Filters and the delay bookkeeping](M07-filters.md) | behaviour cards, runaway points, damping, and designing a coefficient backwards from a target |
| **M8** | [The ingredient list](M08-spectra.md) | Fourier analysis, leakage, tapers, and reading decay off a picture |
| **M9** | [Filling in between](M09-delays.md) | fractional delays, why the filter's own delay matters, and coefficient-change clicks |
| **M10** | [Networks of junctions](M10-networks.md) | the junction rule, rimguides, and joining two materials |
| **M11** | [Grids, error, and pitch-dependent speed](M11-numerics.md) | the speed rule, the two error types, and why triangles beat squares |
| **M12** | [Matrices and rotation](M12-matrices.md) | circulant grids, lossless rotation, and the edge-node caveat |
| **M13** | [Impacts](M13-impacts.md) | the felt force law, why loud is bright, and the honest limitations |
| **M14** | [Stiffness, and how a real material loses energy](M14-stiffness.md) | why stiff materials sharpen high notes, why real objects lose brightness first, and how one filter gets the right shape free |
| **M15** | [Rooms as meshes, and where the technique stops](M15-rooms.md) | one junction rule as drum and as room, and why a small mesh is not a room |
| **M16** | [Two ways to model an instrument](M16-modal-comparison.md) | modal synthesis against a mesh, measured on cost and on accuracy |

Then: [**C2. Hitting a decay target**](capstones/C2-decay.md) — design a damping
rate, then discover and fix the trap.

Then: [**C3. How accurate is a mesh?**](capstones/C3-mesh-accuracy.md) — local
arithmetic against pure geometry, and the difference between the two.

Then: [**C4. Fixing the boundary**](capstones/C4-rimguides.md) — implement rimguides,
measure a one-third improvement, and learn why the rest resists.

---

## Organs: the capstones

C1 to C4 are complete results, each built from the levels before it. They are
listed in place above so the reading order stays sequential.

## Listen to it

Everything above is numbers. Three rendered drum sounds in
[`audio/`](audio/README.md) make the point audibly: an off-centre strike, a centre
strike, and a tighter skin.

---

## Reading paths

**Straight through.** M0 to M13, capstones in place. About 100 hours.

**Only the physics.** M1, M4, M5, M6, C1. You will understand drum pitches without
touching a filter. Roughly 35 hours.

**Only the engineering.** M1, M2, M3, M7, M8, M9, M10, M11, C2, C3. Assumes you
will accept the wave equation rather than derive it. Roughly 60 hours.

**Debugging focus.** M7 (delay bookkeeping), M9 (clicks), M11 (speed constants),
C2 and C4. The commonest physical-modelling bugs, and how to find them. Roughly
25 hours.

**Understanding why models sound wrong.** M14 (loss shape), M15 (boundary
regimes), M16 (method choice). Assumes you have read M7 and M11. Roughly 15
hours.

---

## What each module owes you

Every module ends with a verified number. If you only read the prose, you have the
argument. If you also run the lab, you have the evidence. Both are in the repository
because a course that asks you to trust it is less useful than one that shows its
working.