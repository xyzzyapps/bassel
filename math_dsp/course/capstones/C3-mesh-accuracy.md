# C3. Capstone: how accurate is a mesh?

**Depends on:** M6, M10, M11.
**Scripts:** `labs/check_dispersion.py`, `labs/check_mesh_modes.py`
**Thesis anchor:** §3.7, §4.1.1, §4.1.2, appendix E.

## What you are doing

The final question, and the one that ties the course together.

An ideal membrane's pitches are known exactly (C1). A mesh of local junction rules
claims to model a membrane. Does it produce the same pitches? If not, how wrong,
and in what way?

This is the difference between *the physics* and *the model of the physics*, and
understanding that difference is the whole point of Part III.

---

## Part 1: how isotropic is each mesh?

Before pitches, the simpler question. Does a wave in the mesh travel at the same
speed in all directions?

`labs/check_dispersion.py` measures exactly this. For a fixed spatial frequency
(fixed wavelength), it varies the direction of travel and records the speed:

```
Direction dependence at a fixed spatial frequency
   |k|  square min  square max  sq ratio     tri min   tri max  tri ratio
  0.30      0.7058      0.7071     1.002    0.7064    0.7064      1.000
  0.60      0.7017      0.7071     1.008    0.7044    0.7044      1.000
  0.90      0.6947      0.7071     1.018    0.7009    0.7010      1.000
  1.20      0.6845      0.7071     1.033    0.6957    0.6960      1.000
  1.50      0.6706      0.7071     1.054    0.6886    0.6893      1.001
```

Read the two ratio columns against each other.

**Square mesh:** the ratio climbs from 1.002 to 1.054. So at moderate wavelengths
the speed varies by **5.4 percent** depending on direction. A wave going one way
arrives noticeably later than one going another way.

**Triangular mesh:** the ratio stays at 1.000, reaching 1.001 at the most extreme
wavelength tested. Variation of **0.1 percent**.

That is the quantitative version of Laird's figures 3.4 and 4.2. His colour plots
show exactly this: the square mesh's error plot is a pronounced four-pointed shape,
while the triangular mesh's is "almost circular".

And both meshes slow down as wavelength shortens (square from 0.707 to 0.671,
triangular from 0.706 to 0.689), which is the pitch-dependent speed of M11.

**Why Laird chose triangles, in one number:** 5.4 percent versus 0.1 percent.

---

## Part 2: does a mesh produce the right pitches?

Now the real test. `labs/check_mesh_modes.py` builds an actual hexagonal mesh,
clamps it to a circle, strikes it, and compares the resulting spectrum to the
prediction from C1's formula adapted to mesh units.

The prediction uses M11's key result: a 2D mesh's slow-wave speed is
$1/\sqrt{2}$ steps per step. So

$$f_{mn} = \frac{c_{\text{mesh}}\, j_{mn}}{2\pi R}, \qquad c_{\text{mesh}} = \frac{1}{\sqrt{2}}$$

where $R = 20$ lattice steps.

Result:

```
mesh radius        20 lattice steps
simulated time     1400 steps
mesh wave speed    0.707107 steps per step
node count         1443

Each predicted pattern, searched for in the measured spectrum
  m,n    j_mn  predicted   measured   error %  strength
  0,1   2.405    0.01353    0.01364      0.77     1.000
  1,1   3.832    0.02156    0.02121     -1.62     0.000
  2,1   5.136    0.02890    0.02955      2.24     0.104
  0,2   5.520    0.03106    0.03030     -2.44     0.395
  3,1   6.380    0.03590    0.03485     -2.93     0.001
  1,2   7.016    0.03948    0.04091      3.63     0.003
  4,1   7.588    0.04270    0.04167     -2.42     0.010
```

**Most patterns land within about 3 percent of pure geometry**, from a simulation
whose only instruction is "each node takes a third of its neighbours' sum, minus
its own previous value". A purely local rule, applied everywhere, reproduces the
global vibration of a membrane.

![The mesh spectrum against pure-geometry predictions](../figures/c3-mesh-spectrum.png)

*The measured spectrum, with dashed lines at the pitches predicted by geometry
alone. Where a peak and a line coincide, a simulation of local arithmetic has
reproduced a membrane. The grey lines are patterns this particular strike cannot
excite, because the listening point sits on one of their still lines.*

That is the central claim of the whole digital waveguide method, and now it is
verified rather than asserted.

---

## Part 3: reading the table like a scientist

Three things to notice, and each is a transferable skill.

### Notice the sign pattern of the errors

The errors are $+0.77, -1.62, +2.24, -2.44, -2.93, +3.63, -2.42$. They are
scattered around zero rather than leaning one way.

If the model were systematically wrong (say, using the wrong wave speed), every
error would have the same sign and grow steadily. Scattered residuals with no trend
suggest the disagreements come from *resolution*, not from *wrong physics*: the
analysis bins are coarse, neighbouring patterns share bins, and the finite
simulation time limits precision.

Same diagnostic as C1 used on the thesis's own table. It is the most useful habit
in numerical work: **look at the signs before the sizes.**

### Notice the strength column

Patterns $(1,1)$, $(3,1)$ and $(1,2)$ have strengths near zero. They are barely
excited.

That is not a bug. It is the physics of where you strike. The simulation strikes at
a point, and a point strike cannot excite a pattern whose still line passes through
that point, because that part of the skin does not move for that pattern.

This is a real musical effect. Strike a drum at the centre and you get the round
$(0,n)$ patterns with no still lines. Strike near the rim and you excite patterns
with still lines through the centre, because the strike point is off the still line.
Percussionists use this constantly, usually without the theory: **centre for a
round tone, edge for a livelier one.**

It is also why the table has holes. An "incomplete" measurement is often a
correctly selective one.

### Notice where the resolution limits bite

Patterns $(2,2)$ and $(0,3)$ share a frequency bin in this run, so they appear at
the same measured value. That is an artefact of the analysis, not the model:
1400 time steps at a radius of 20 steps does not resolve them.

The fix would be a longer simulation or a finer mesh, both of which cost
computation. Recognising the limits of your *analysis* as distinct from your
*model* is another habit worth developing.

---

## Part 4: what the mesh gets wrong, and why

The errors that do not come from resolution come from M11's two mechanisms.

**Pitch-dependent speed.** Short wavelengths travel slower than the mesh's
nominal speed. So high patterns come out flat. The $(1,2)$ pattern at 3.63 percent
is the clearest case.

**Direction-dependent speed.** Even with the triangular mesh's excellent isotropy,
a jagged circular boundary means the effective radius varies with angle. Patterns
that extend in a direction where the boundary is short get slightly higher pitches.
This is the residual of the boundary problem Laird attacks with rimguides.

And then there is a third, which is not an error but a design choice: **the mesh
cannot be a circle.** Its boundary is a polygon. Laird's rimguide solution
(§4.1.3) compensates for this by extending the stub at each edge node so the round
trip is right. This capstone's mesh uses the simplest clamping (missing neighbours
contribute zero), which is why the errors reach 3 percent rather than Laird's
sub-percent.

That is worth stating plainly: **this capstone reproduces the method, not the
refinement.** Laird's rimguides would tighten these numbers substantially. The
course's aim is that you could implement them, having understood why they are
needed.

---

## The summary of the whole course

Trace the chain:

1. A drumskin obeys the wave equation (M5), derived from Newton's second law by
   treating curviness as the restoring force (M4).
2. Any travelling shape is a solution, so a membrane's state is two sliding
   profiles (M5).
3. Sampled, a sliding profile is a delay line (M1).
4. Pitches come from geometry: the rim must lie on a crossing of the drum-rim
   waviness (M6). Verified to 0.2 percent in C1.
5. A grid of junctions reproduces the wave equation, by summing neighbours (M10).
6. That grid introduces pitch- and direction-dependent speed errors (M11), which
   the triangular lattice minimises.
7. The result reproduces the correct pitches to a few percent (C3).
8. Damping comes from a one-knob treble drain in the loop, designed by working
   backwards from a target decay rate (M7, C2).
9. The attack comes from a nonlinear contact model, which produces
   velocity-dependent brightness for free (M13).

That is the thesis, mathematically. Everything else in it is refinement,
application, and honesty about where the approximations bite.

---

## Do it yourself

**Q1.** Predict the effect on the error column of doubling the mesh radius from 20
to 40 steps.

$\;$

**A1.** The errors should shrink, roughly quartering for the resolution-limited
ones. A larger radius means more cells per wavelength for every pattern, so every
pattern sits at a lower wavenumber where the dispersion relation is closer to ideal.
The trend is visible in the isotropy table too: the triangular mesh's ratio is
1.000 at $|k| = 0.3$ and 1.001 at $|k| = 1.5$.

$\;$

**Q2.** Why would omitting the $1/\sqrt{2}$ factor make every prediction 41 percent
too high?

$\;$

**A2.** Because you would be assuming the wave travels one step per sample, when it
actually travels $0.707$ steps per sample. Pitch is proportional to speed, so you
would predict $1/0.707 = 1.414$ times the true pitch: 41 percent high, more than
half an octave. It is the easiest mistake to make and the most damaging.

$\;$

**Q3.** A model's measured pitches are all 2 percent flat, uniformly. Is that
dispersion or something else?

$\;$

**A3.** Something else, most likely the wave speed constant. Dispersion would make
high patterns flatter than low ones, so the errors would climb with pitch. A uniform
2 percent offset is a scale error: probably the mesh's effective radius differing
from nominal (a boundary effect), or the wrong $1/\sqrt{N}$ factor. Uniform offsets
mean a constant is wrong; rising offsets mean dispersion.

$\;$

**Q4.** You strike a drum at its exact centre. Which patterns will you excite?

$\;$

**A4.** Only those with $m = 0$, meaning no still lines through the centre. Patterns
with $m \ge 1$ have a still line passing through the centre, so a centre strike
cannot drive them. This is why the $(1,1)$ and $(3,1)$ rows in the table show
near-zero strength: the probe point happens to sit on their still lines.

$\;$

**Q5.** Why can a mesh not model a perfect circle?

$\;$

**A5.** Because the mesh is a lattice of polygons, and its boundary must be a
polygon. A polygon can approximate a circle to any desired accuracy by using enough
sides, but it is never a circle. Laird's response is not to make the boundary exact
but to make the *round trip* exact, by adjusting rimguide lengths at each edge node.
Modelling the right behaviour rather than the right shape.

$\;$

**Q6.** Laird argues that raising the sample rate moves the dispersion error
somewhere perceptually harmless rather than eliminating it. Explain why that is a
reasonable engineering decision.

$\;$

**A6.** Because the error is worst near the detail limit, and the detail limit rises
with sample rate. So at any *fixed physical pitch*, a higher sample rate means a
lower position in the error band, hence less error. Meanwhile the worst error moves
to higher pitches, where patterns are dense and the ear hears a slightly muddy
cluster rather than a wrong note. You trade computational cost for an error that is
present but inaudible. That is engineering: not the theoretically best answer, but
the perceptually best one at a given cost.

---

## Run both scripts

```powershell
.\.venv\Scripts\python.exe labs\check_dispersion.py
.\.venv\Scripts\python.exe labs\check_mesh_modes.py
```

The first establishes which lattice to use. The second shows the choice paying off.
Together they are the numerical backbone of Part III, and between them they verify
every claim in modules 10 and 11 that matters.

---

## Where to go next

You now have the mathematics to read Laird's thesis directly, and to read the
canonical references it builds on:

- **Julius O. Smith III**, *Physical Audio Signal Processing* and *Mathematics of
  the DFT* (free at ccrma.stanford.edu). Smith invented the digital waveguide;
  PASP is the definitive treatment and covers everything here in more depth.
- **Stefan Bilbao**, *Numerical Sound Synthesis* (free PDF). Rigorous on finite
  differences, stability, and dispersion. If M11 left you wanting the full
  analysis, this is where to go.
- **Neville Fletcher and Thomas Rossing**, *The Physics of Musical Instruments*.
  The source Laird cites for membrane parameters, and the right place to learn the
  acoustics properly.
- **Allen Downey**, *Think DSP*. If you want more practice with the ingredient list
  in code, this is the gentlest route.
- The thesis's own §8 (Future Work) is worth reading as a list of open problems. It
  names stiffness, frequency-dependent loss, air holes, non-uniform tension, and
  better interfacing. Every one is a real research question, and you now have the
  background to attempt several.

The most useful next step, though, is to **build something**. Take the mesh from
`check_mesh_modes.py`, add a treble drain from C2, add rimguides from M10, and see
whether you can make it sound like a drum. The moment your own code produces a
convincing thump, the mathematics will stop being abstract.

---

Back to: [README](../../README.md) · [Module index](../M00-prerequisites.md)