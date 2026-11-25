# M11. Grids, error, and pitch-dependent speed

**Thesis anchor:** §3.7.2 (dispersion error), §4.1.2 (triangular mesh dispersion,
equations 4.1.3 to 4.1.8), §5.1.1 and 5.1.2 (3D meshes), appendix E (the full
calculation), figures 3.4 and 4.2.

## Names you will meet

- **Finite difference**: replacing a slot with a difference of nearby values.
- **Truncation error**: the leftover tail of that replacement.
- **Dispersion relation**: the rule connecting frequency to wavelength.
- **Dispersion error**: the model's speed differing from the true speed.
- **Isotropy**: the same in all directions.
- **Anisotropy**: different in different directions.
- **Wavenumber**: how many cycles fit in a given distance, $k$.
- **CFL condition**: the limit on how big a time step can be relative to a cell.
- **Plane wave**: a wave whose crests are straight parallel lines.

Plain words after this box: **pitch-dependent speed**, **direction-dependent
speed**, **grid error**.

---

## The idea

### The mesh is not free

M10 gave us a beautifully simple mesh rule: each node takes a third of its
neighbours' sum, minus its own previous value. It is cheap, local, and it
reproduces the wave equation.

But it does **not** reproduce it exactly. Something is slightly wrong, and the way
it is wrong is specific and predictable. Understanding that error is what separates
someone who can use a mesh from someone who can debug one.

### Where the error comes from: the leftover tail

Recall M4: a slot is nearly a difference of neighbours,

$$f'(x) \approx \frac{f(x+h) - f(x-h)}{2h}$$

with a leftover tail of order $h^2$. And from M3, that leftover is not random: it
is a specific set of terms.

Apply the same reasoning to the mesh. Its update is a discretised version of
"curviness", so its leftover tail contains higher-order curvature terms. Those
terms are physically equivalent to the medium being slightly **stiff** in a way
that depends on wavelength.

So the mesh behaves like a real stiff string. And a real stiff string has
**pitch-dependent speed**: high pitches travel faster than low ones. The mesh
therefore does too, and the amount depends on how fine the grid is relative to the
wavelength.

### Making it precise with a plane wave

To measure the error you need a test wave whose speed you can calculate. Use a
**plane wave**: crests are straight parallel lines, all points on a crest move
together, and it travels in one direction.

Write it as an arrow of unit length rotating at rate $\omega$, whose spatial
pattern also repeats every $k$ steps:

$$v = e^{j(\omega n - k \cdot x)}$$

where $n$ is the time index, $x$ is the position on the grid, and $k$ is the
**wavenumber** (cycles per step, times $2\pi$). This is called a **trial guess**
in M0's glossary: we assume this form because it usually works, then see what
constraint it imposes.

Substitute it into the junction rule. Each neighbour is offset by some direction
$d_i$ from the node, so:

$$e^{j\omega} + e^{-j\omega} = \frac{2}{N}\sum_{i=1}^{N} e^{-j k \cdot d_i}$$

which simplifies to

$$2\cos\omega = \frac{2}{N}\sum_i \cos(k \cdot d_i)$$

**This one line is the entire theory of mesh error.** It is the rule that links
wavenumber to pitch: for a given $k$, it says what temporal frequency $\omega$ the
mesh will produce. Feed it a spatial pattern and it tells you the pitch.

From that you get the wave's speed:

$$c_{\text{mesh}}(k) = \frac{\omega(k)}{|k|}$$

If $c_{\text{mesh}}$ came out the same for every $k$ and every direction, the mesh
would be perfect. It does not, and the ways it differs are the two error types.

### Error type one: pitch-dependent speed

Take a slow wave (small $k$). Expand both sides of that rule with
Taylor series from M3, and the leading terms give

$$\omega \approx |k|/\sqrt{2} \quad\text{so}\quad c \to 1/\sqrt{2}$$

for a 2D mesh. That is Laird's equation 4.1.4 area, and appendix E.40 to E.42
generalises it: **in $N$ dimensions the slow-wave speed is $1/\sqrt{N}$**.

That is a wonderful result. It means a 2D mesh at 22,050 samples per second
carries waves at $0.707 \times 22050 = 15,592$ steps per second, not 22,050. And a
3D mesh at $1/\sqrt{3} = 0.577$. This matters practically: it is the number you
must use to convert a mesh's physical size into a pitch. Capstone C3 uses it, and
without it every predicted pitch would be 41 percent wrong.

Now increase $k$ (shorter wavelength). The higher-order terms enter and $c$ falls
below $1/\sqrt{2}$. So **short wavelengths travel slower than long ones.** This is
the opposite of a real stiff string, where short wavelengths travel faster, but it
is the same phenomenon: speed depends on pitch. Laird says of the stiff medium
that "Stiffness causes the speed of wave travel to become frequency dependent, a
phenomenon known as dispersion" (his term for pitch-dependent speed), and the grid
does something analogous for a
different reason.

The practical consequence: **the highest pitches of a mesh model come out flat**,
and the flatter the closer they are to the detail limit. That is why capstone C3's
errors grow with pitch, and why Laird notes that raising the sample rate pushes the
error "closer to the high end of the audible range".

![Wave speed falls as wavelength shortens](figures/m11-dispersion.png)

*The ideal medium would be a flat horizontal line. Both meshes sag below it as the
wavelength shortens toward the grid spacing, which means short waves run slow and
high patterns come out flat. The triangular mesh sags less steeply.*

### Error type two: direction-dependent speed

Now the subtler and more damaging one.

That rule involves $\sum_i \cos(k \cdot d_i)$, which depends on the
**directions** $d_i$ of the ports relative to the wave's direction. So the speed
depends on which way the wave is going.

In a square mesh the ports point along the axes and diagonals. A wave travelling
along an axis sees a different neighbour pattern than a wave travelling at 45
degrees. The difference is dramatic at high frequencies.

Laird's figure 3.4 shows this as a colour plot: dark where waves are slow, light
where fast, plotted against direction and frequency. He notes "the dispersion
error is noticeably direction dependent". In plain words: **the model is a
different shape depending on which way you look at it.**

For a drum that is a disaster. A drum is a circle; a direction-dependent mesh is
not. So the model resonates at the wrong pitches and, worse, the error depends on
which pattern you are looking at, which means the *relationships* between pitches
are wrong. Since the relationships are what make a drum sound like a drum (M6),
this error is perceptually important even when it is numerically small.

### Why Laird chose triangles

His fix is a different grid, and it is the cleverest choice in the thesis.

A **triangular mesh** has ports every 60 degrees rather than every 45. Six
evenly-spaced directions sample the circle more uniformly than four, so a wave
sees a more nearly direction-independent neighbourhood.

Laird's figure 4.2 shows the result: the colour plot's shading is "almost circular
in shape", demonstrating that the triangular mesh "has near direction independent
dispersion error" (pitch-dependent speed that also depends on direction). He adds
that it is "the densest 2D arrangement of nodes
interconnected by unit length waveguides", because the minimum number of equal
lines that enclose an area is three.

So the choice is not arbitrary. It is the densest lattice, and it is the most
nearly isotropic one. Capstone C3 measures the difference and gets a striking
result: at moderate wavenumbers the square mesh's speed varies by 5.4 percent
depending on direction, while the triangular mesh varies by 0.1 percent.

![Wave speed versus direction for both meshes](figures/m11-isotropy.png)

*The radial axis is zoomed hard, because otherwise the difference is invisible.
The square mesh traces a four-lobed clover: waves along the axes and waves along
the diagonals travel at different speeds. The triangular mesh traces a nearly
perfect circle. That picture is Laird's figures 3.4 and 4.2, and it is the entire
reason he chose triangles.*

### A mathematical footnote about the thesis's own equation

Laird's equations 4.1.3 and 4.1.4 give the triangular mesh's speed rule as

$$c(\omega) = \frac{\arctan(\sqrt{3}b)}{\sqrt{3}|k|}, \qquad
b = -\frac{3}{4}\cos\omega_y + \frac{1}{4}\cos(2\omega_x - \omega_y)
    + \frac{1}{4}\cos(-2\omega_x - \omega_y)$$

Two honest observations.

First, the scan is corrupt here. The symbols in the PDF's text layer are partly
unreadable, which is why the course derives the relation from the junction rule
instead of copying his formula. The general method above gives the same physics.

Second, his expression is written in coordinates rotated to the mesh's own axes
rather than to the page's horizontal and vertical. That is a sensible choice for
analysis but it makes the formula look unlike the square-mesh version.

The check that matters is whether the *conclusions* reproduce: near-isotropy,
$1/\sqrt{2}$ slow-wave speed, errors growing toward the detail limit. All three
are confirmed in `labs/check_dispersion.py`. When a source's formula is illegible,
**re-derive from first principles and check the claims rather than the symbols.**

### Why the answer is to raise the sample rate, not to fix the formula

You might think Laird should simply correct for the error. He discusses this:
others have worked on "correcting the dispersion" (§4.1.2), and interpolation
techniques reduce the angular error.

But his judgment is more practical, and worth quoting: "more accurate models could
also be achieved by increasing the sample rate of the model. Doing so increases the
maximum possible frequency modelled by the mesh, and so the grid error
affects frequencies closer to the high end of the audible range. In addition, as
the higher frequency modes of 2D shapes are more dense in the spectrum this error
may be imperceptible to the ear."

That is a subtle argument and it is worth unpacking. The error is not being
reduced; it is being *moved*. By raising the sample rate, the error stays at the
same relative position (a fixed fraction of the detail limit) but that position is
now higher in absolute pitch, where there are more patterns and they are closer
together. So the error smears a dense cluster rather than displacing an isolated
low pattern. The ear hears the former as noise and the latter as wrong notes.

**This is the kind of argument that separates theory from practice.** The
mathematically pure answer (reduce the error) is not the perceptually best answer
(move the error somewhere harmless). Laird gets this right, and it is a good
lesson in engineering judgment.

### The stability limit

One more numerical constraint. A finite difference scheme cannot use an arbitrary
time step. The wave must not travel more than one cell per step, or the scheme
becomes unstable and explodes.

That condition is the **CFL condition** (Courant, Friedrichs, Lewy). In mesh
terms: the time step must satisfy

$$\text{wave travel per step} \le \text{one cell}$$

The $\omega \le \pi$ bound in that rule is the same statement in
frequency language: above a certain wavenumber, $\cos\omega$ would need to exceed
one, which has no real solution, meaning the pattern cannot exist on the grid.

This is why the rule only holds up to a band edge, and why the lab
reports a maximum usable wavenumber. Beyond it, the formula produces garbage
(negative values, wild numbers) rather than a fast wave.

### The 3D version, and a lovely geometric fact

Chapter 5 needs a 3D mesh for the air inside the drum. Laird considers several:

- **Tetrahedral**: 4 ports, the 3D analogue of the triangular mesh. Speed
  $1/\sqrt{3}$.
- **Rectilinear, 6-port**: a cubic lattice, ports along the axes. Direction
  dependent, like the square mesh.
- **Dodecahedral**: 12 ports, very nearly isotropic. Speed $1/\sqrt{3}$.

He chooses the dodecahedral, and appendix E.2 proves its speed. The proof is
worth admiring: he shows the mesh update is equivalent to a finite difference
along six axes, and uses a beautiful observation:

$$c = \frac{1}{\sqrt{N}}$$

where $N$ is the number of spatial dimensions. He asks, naturally, whether this
holds for any mesh, and it does for the ones he checks. His equations E.40 to E.42
state it.

The 3D coordinates of the dodecahedral nodes involve the golden ratio, which is a
detail rather than a principle. The principle is that **a more symmetrical set of
port directions gives a more nearly isotropic mesh**, and the dodecahedron has the
most symmetrical set available in 3D.

---

## Questions and answers

**Q1.** Why is the slow-wave speed $1/\sqrt{2}$ rather than 1?

$\;$

**A1.** Because the mesh's second time difference and second space difference are
not scaled the same way. The junction rule sums six neighbours and divides by
three, and when you expand both sides for slow waves the constants settle at
$1/\sqrt{2}$. It is a consequence of the geometry: a diagonal step in a square grid
covers $\sqrt{2}$ cells, so a wave that moves one cell per sample along an axis
moves $\sqrt{2}$ cells per sample diagonally, and the isotropic average comes out
at $1/\sqrt{2}$. Note that the *same* value arises for the 4-port and 6-port
meshes, which is why Laird can state $1/\sqrt{N}$ as a general rule.

$\;$

**Q2.** A 2D mesh runs at 22,050 samples per second. What is its slow-wave speed
in steps per second?

$\;$

**A2.** $22050/\sqrt{2} = 15,592$ steps per second. So a mesh radius of 20 steps
corresponds to a round trip of 40 steps, which takes $40/15592 = 2.57$ ms, giving
a slowest pattern at about 390 Hz. Capstone C3's first measured pitch is in that
ballpark, confirming the number.

$\;$

**Q3.** Why does direction dependence matter more for a drum than pitch-dependent
speed?

$\;$

**A3.** Because a drum is a circle, so it has patterns at many orientations. If the
mesh's speed depends on direction, then a pattern that extends north-south and one
that extends east-west on the same circle get different pitches, even though they
should be identical. That breaks the circular symmetry that defines the instrument.
Pitch-dependent speed, by contrast, just makes high patterns flat, which is a
uniform mistuning the ear tolerates as "slightly dull" rather than "wrong".

$\;$

**Q4.** The square mesh's direction spread at $|k| = 1.5$ is 5.4 percent. What does
that mean in pitch terms?

$\;$

**A4.** A pattern oriented one way comes out at a pitch 2.7 percent above the mean
and another at 2.7 percent below: a spread of about 46 cents, nearly half a
semitone. On a drum with adjacent patterns tens of Hz apart, that is enough to
scramble the relationships that make it sound like a drum.

$\;$

**Q5.** Explain why raising the sample rate does not reduce the *relative* error
but does reduce the *perceived* error.

$\;$

**A5.** The error is a fixed function of $k$ measured in cells per cycle. Raising
the sample rate makes cells smaller, so a given physical wavelength now spans more
cells, meaning it sits at a lower $k$ and gets less error. So the relative error
*at a given physical pitch* does fall. But the *worst* error still occurs at the
same fraction of the detail limit, so it moves to higher absolute pitches where
patterns are denser. Both effects help; the second is what Laird emphasises.

$\;$

**Q6.** Why can the speed rule not be evaluated beyond a certain
wavenumber?

$\;$

**A6.** Because $\cos\omega$ must lie between $-1$ and $1$. For large enough $k$
the right-hand side falls outside that range, which means no real $\omega$ exists:
such a pattern cannot propagate on that grid. That is the band edge, and it is the
grid analogue of a physical limit, related to the CFL condition.

$\;$

**Q7.** What would happen if you ignored the $1/\sqrt{2}$ factor when setting up a
model's dimensions?

$\;$

**A7.** Every pitch would come out 41 percent too high, because you would be
assuming the wave travels at the sample rate rather than $0.707$ times it. Capstone
C3 shows this: with the correct factor, measured pitches land within 3 percent of
theory; without it, they would be 41 percent off in one direction, which is more
than half an octave. It is the single easiest mistake to make in mesh modelling.

$\;$

**Q8.** Why does a triangular mesh have less direction dependence than a square
one, in terms of the neighbour sum?

$\;$

**A8.** Because the sum $\sum_i \cos(k\cdot d_i)$ over port directions is more
nearly constant when the directions are more evenly spread. Six directions 60
degrees apart sample the circle better than four at 45 degrees, so as the wave's
direction changes, the sum changes less. At the extreme, infinitely many evenly
spaced directions would give a sum independent of direction, and perfectly
isotropic behaviour.

$\;$

**Q9.** Laird says the triangular mesh "supports the widest bandwidth of
frequencies" (citing Fontana and Rocchesso). What does that mean in this context?

$\;$

**A9.** It means the usable band (where a real $\omega$ exists) extends furthest
before hitting the band edge, so more of the detail-limit range is available for
actual sound. A mesh with a narrow band would force you to oversample heavily to
represent high pitches at all.

---

## Numerical sanity check

`labs/check_dispersion.py` is the module's evidence, and it reports three things.

```
DC wave speed: limit as the plane wave becomes very slow
              mesh   |k|=1e-4   |k|=1e-5     limit  1/sqrt(N)
2D square (4-port)   0.707107   0.707107  0.707107   0.707107
2D triangle (6-port)   0.707107   0.707107  0.707107   0.707107

For a 1D chain the ports are left and right, giving exactly c = 1.
   measured c = 1.000000   1/sqrt(1) = 1.000000
```

The $1/\sqrt{N}$ law, confirmed: 1 in 1D, $1/\sqrt{2}$ in 2D, and Laird's appendix
E.40 gives $1/\sqrt{3}$ in 3D.

```
Direction dependence at a fixed spatial frequency
   |k|  square min  square max  sq ratio     tri min   tri max  tri ratio
  0.30      0.7058      0.7071     1.002    0.7064    0.7064      1.000
  0.60      0.7017      0.7071     1.008    0.7044    0.7044      1.000
  0.90      0.6947      0.7071     1.018    0.7009    0.7010      1.000
  1.20      0.6845      0.7071     1.033    0.6957    0.6960      1.000
  1.50      0.6706      0.7071     1.054    0.6886    0.6893      1.001
```

Read the ratio columns. The square mesh's ratio climbs from 1.002 to 1.054: that
5 percent is the direction dependence of figure 3.4. The triangular mesh stays at
1.000 throughout, which is the near-isotropy of figure 4.2.

Both meshes slow down as $|k|$ grows (0.707 down to 0.671 and 0.689), which is the
pitch-dependent speed. The triangular mesh slows more gradually and more evenly,
which is why it is the better choice.

---

Next: [M12. Matrices and rotation](M12-matrices.md)