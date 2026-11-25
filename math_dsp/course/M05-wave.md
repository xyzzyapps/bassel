# M5. Where the wave equation comes from

**Thesis anchor:** §3.1 and §3.1.1 (the wave equation and d'Alembert's
solution); appendix C.1, C.2, C.3; §3.8 (stubbornness).

## Names you will meet

- **Wave equation**: the relation between curviness and acceleration that any
  stretched medium obeys.
- **Tension**, $T$: the pull along a stretched sheet or string.
- **Areal density**, $\mu$: mass per unit area.
- **d'Alembert's solution**: any wobble travelling left plus any wobble
  travelling right.
- **Superposition**: two solutions added give another solution.
- **Impedance**, $R$: stubbornness, force needed per unit of velocity.
- **Boundary condition**: a statement about what happens at the edge.

Plain words after this box: **curviness**, **stubbornness**, and "the two-shape
solution".

---

## The idea

### Deriving it, in four sentences

Take a small patch of stretched skin. Tension pulls it toward the middle of
whatever curve it sits on. The net pull is proportional to its curviness (M4).
Its acceleration is the pull divided by its mass. Therefore:

$$\text{acceleration} = \frac{\text{tension}}{\text{mass per area}} \times \text{curviness}$$

Write that out:

$$\frac{\partial^2 y}{\partial t^2} = \frac{T}{\mu}\,\frac{\partial^2 y}{\partial x^2}$$

That is the wave equation. Laird's equation 3.1.1 has the same content. The
whole of appendix C.1 is a careful version of those four sentences, and it is
worth reading once to see the bookkeeping, but the physics is exactly this.

### The constant is a speed squared

The combination $T/\mu$ has units of speed squared. Check:

$$\frac{T}{\mu} = \frac{\text{N/m}}{\text{kg/m}^2} = \frac{\text{kg}\cdot\text{m}/\text{s}^2/\text{m}}{\text{kg}/\text{m}^2} = \frac{\text{m}^2}{\text{s}^2}$$

So we name it $c^2$, and $c$ is the speed at which disturbances travel:

$$c = \sqrt{\frac{T}{\mu}}$$

This is the same formula as a guitar string's pitch, and it is worth
internalising: **tighter means faster, heavier means slower.** A tight drumskin
sings high; a thick one sings low. The square root means doubling the tension
only raises the speed by 41 percent.

### The two-shape solution

Now the most beautiful result in the course, and the reason the digital
waveguide exists at all.

Any function of the form

$$y(x,t) = S_{\text{right}}(x - ct) + S_{\text{left}}(x + ct)$$

solves the wave equation, for *any* shapes whatsoever. M4 proved it by the chain
rule. Sines, square waves, drum hits, speech: all of them work, all of them
travel, all of them pass through each other unchanged.

This is **d'Alembert's solution**, published in 1747, and Laird's equation 3.1.3:

$$y(x,t) = y_r(x - ct) + y_l(x + ct)$$

![Two shapes sliding past each other](figures/m5-two-shapes.png)

*Three snapshots in time. The blue shape slides right, the red shape slides left,
and the heavy black line is what the drumskin actually does. Any motion of a
stretched medium is this and nothing more.*

Look at what it says. The entire complicated motion of a drumskin is just two
shapes sliding past each other in opposite directions. Nothing else is
happening. When you press a finger in the middle of a drum, you are changing
where those two shapes reflect; you are not creating anything new.

**This is why a waveguide is a pair of delay lines.** To store the state of a
membrane, all you need is one shape going right and one shape going left. Each
shape is a list of values. Moving time forward shifts the lists. That is the
whole algorithm.

### Why it works: the shapes are independent

The deep reason the two-shape solution works is that the two shapes never
interact. A right-going shape is not affected by a left-going shape passing
through it, because the equation is linear: if you add two solutions, you get
another solution. That is **superposition**.

Linearity is not a lucky accident. It is the small-amplitude assumption from M4
paying off. Keep the amplitude small and the equation stays linear and the shapes
stay independent. Hit the drum hard enough to stretch the material beyond its
elastic range and the linearity breaks, which is why real drums sound different
when you hit them hard, and why the thesis restricts itself to small amplitudes.

### What happens at the edges

A shape travelling right does not know the edge is coming. When it arrives, one
of two things happens:

- **The edge cannot move** (a clamped drumskin at the bearing edge). The
  right-going shape reflects as a left-going shape, flipped upside down, so that
  the sum at the edge is always zero. Laird expresses this as $v^- = -v^+$
  (his equation 3.7.7).
- **The edge is free** to move. Then the shape reflects without flipping.

These are **boundary conditions**, and they are what turn a waveguide into a
*drum* rather than an infinite sheet. An infinite sheet has no pitches; it just
carries shapes forever. It is the bouncing off the edges, round and round, that
creates the standing patterns and therefore the notes.

This is why the thesis spends so much effort on the boundary. Section 4.1.3 is
entirely about modelling a **curved** edge, because a real drum is a circle, and
a grid of square cells is not.

### Stubbornness, and joining two materials

When a wave arrives at a boundary between two different materials, part of it
passes through and part reflects. How much of each is decided by **stubbornness**:

$$R = \mu c = \sqrt{\mu T}$$

Two facts to hold onto:

- Stubbornness is force needed per unit of velocity. A stiff, heavy medium is
  stubborn.
- If the two materials have the **same** stubbornness, nothing reflects. The
  wave passes through as if there were no boundary at all.

Laird leans on this heavily. In §6.1 he joins a membrane mesh to an air mesh and
scales the connecting guides so that the stubbornness matches. He then reports
that the residual reflection is "very small", which is the numerical proof that
his matching worked. Capstone C3's mesh has the same idea at the rim.

The 2D case is awkward, and it is worth knowing why: a point force on a
membrane gives infinite acceleration, which is nonsense. So the force must be
spread over an area, and the stubbornness must be defined for a patch rather than
a point. Laird's §4.1.5 derives exactly this, using the geometry of one hexagonal
cell. He notes it did not exist in the literature before, which is a reminder
that this is genuinely original work rather than textbook material.

### The air inside, and the 3D version

The same equation holds in three dimensions:

$$\frac{\partial^2 p}{\partial t^2} = c^2\left(\frac{\partial^2 p}{\partial x^2} + \frac{\partial^2 p}{\partial y^2} + \frac{\partial^2 p}{\partial z^2}\right)$$

with $p$ the pressure instead of displacement, and $c \approx 343$ m/s in air.
The total-curviness-on-the-right is the Laplacian from M4.

The interior of a drum is a 3D air cavity with a membrane at one end. That is
why the thesis needs both the 2D membrane model (chapter 4) and the 3D air model
(chapter 5), joined by the stubbornness matching of chapter 6. The air's wave speed
is roughly 4.5 times the membrane's (343 versus 75 m/s), which means the air mesh
needs far fewer cells for the same physical size. Laird notes this explicitly:
"due to the relatively fast wavespeed of sound in air the 3D air mesh model will
have the lowest density."

### The pitch of a drum, roughly

One result to carry forward. For a circular membrane of radius $r$, the pitches
are

$$f_{mn} = \frac{j_{mn}\, c}{2\pi r}, \qquad c = \sqrt{\frac{T}{\mu}}$$

where $j_{mn}$ are the places the drum-rim waviness crosses zero (module 6). The
structure is worth reading even before you know what $j_{mn}$ is:

- Pitch is proportional to wave speed, so **tighter is higher**.
- Pitch is inversely proportional to radius, so **bigger is lower**.
- The numbers $j_{mn}$ set the *ratios* between the drum's various patterns.

Capstone C1 checks this against Laird's own table and gets agreement to within
0.2 percent. The physics is not approximate there; the numbers are exact for an
ideal membrane.

---

## Questions and answers

**Q1.** A membrane has tension 3500 N/m and areal density 0.6216 kg/m². What is
its wave speed?

$\;$

**A1.** $c = \sqrt{3500/0.6216} = \sqrt{5630} = 75.0$ m/s. That is the number
Laird uses throughout, and it is far slower than sound in air (343 m/s), which
is why a drumskin's patterns are spaced widely in pitch while an air cavity's are
crammed together.

$\;$

**Q2.** If you double the tension, by what factor does the pitch rise?

$\;$

**A2.** $\sqrt{2} = 1.414$. So doubling tension raises the pitch by 41 percent,
which is about 6 semitones. This is why tuning a drum takes a delicate touch;
small tension changes are audible.

$\;$

**Q3.** Two identical waveguides carry waves in opposite directions. One has
shape A going right and one has shape B going left. What is the displacement at a
point where A is at $+2$ mm and B is at $-0.5$ mm?

$\;$

**A3.** $2 + (-0.5) = 1.5$ mm. The displacements add. This is superposition, and
it is literally one addition per node in Laird's mesh.

$\;$

**Q4.** A clamped edge. A right-going shape of $+3$ arrives. What leaves?

$\;$

**A4.** A left-going shape of $-3$. The sum at the edge is $3 - 3 = 0$, so the
edge stays put, as a clamped edge must. Laird's equation 3.7.7 is exactly this
sign flip, and it is what a rimguide implements.

$\;$

**Q5.** Why does an infinite membrane have no distinct pitch?

$\;$

**A5.** Because nothing bounces back. A shape just leaves and never returns, so
there is no round trip, no repeating pattern, and therefore no frequency at which
it prefers to vibrate. Pitches come from confinement. This is also why a large
drum is lower than a small one: the round trip is longer, so it repeats less
often per second.

$\;$

**Q6.** Two materials meet. One has stubbornness 100, the other 100. How much
reflects?

$\;$

**A6.** None. Equal stubbornness means the boundary is invisible to the wave. If
instead the far side had stubbornness 300, a substantial fraction would reflect,
because the wave "sees" a much harder medium and cannot push it efficiently.

$\;$

**Q7.** Why is a 2D stubbornness harder to define than a 1D or 3D one?

$\;$

**A7.** In 1D you push a point on a string. In 3D you push a plane of air with a
pressure. In 2D, pushing an infinitely small point on a membrane gives infinite
acceleration, which is physically meaningless. So the force must act over a
finite patch, and the stubbornness must be defined as force-on-a-patch divided by
the patch's velocity. Laird derives this from one cell's mass and area in §4.1.5.

$\;$

**Q8.** The air inside a drum travels at 343 m/s, the skin at 75 m/s. Which mesh
needs more cells to model the same physical size, and why?

$\;$

**A8.** The skin's mesh, by a factor of about 4.5. Cell size is
$c/f_s$, so a slower medium needs smaller cells to represent the same region at
the same sample rate. This is why the thesis's air model is coarser than its skin
model, and why the interfacing in §6.1 has to cope with very different densities.

---

## Numerical sanity check

Verify the wave equation itself, and the speed formula, numerically:

```powershell
.\.venv\Scripts\python.exe -c "import numpy as np; c=75.0; x=np.linspace(-2,2,4001); t=0.01; S=lambda u: np.exp(-u*u)*np.sin(8*u); y=lambda xx,tt: S(xx-c*tt)+S(xx+c*tt); h=x[1]-x[0]; d2x=(y(x+h,t)-2*y(x,t)+y(x-h,t))/h**2; dt=1e-5; d2t=(y(x,t+dt)-2*y(x,t)+y(x,t-dt))/dt**2; scale=float(np.max(np.abs(c*c*d2x))); print(round(float(np.max(np.abs(d2t-c*c*d2x)))/scale,10))"
```

This builds an arbitrary two-shape solution with speed 75 m/s and checks whether
acceleration equals $c^2$ times curviness. It prints `2.6e-06`: the identity holds
to six decimal places for a shape that is not a sine. Which is exactly what M5
claims, since the chain rule never used the shape.

A note on the step size, because it is a lesson worth having early. This check
fails if the time step is made *smaller* than about $10^{-5}$. At $10^{-6}$ the
two nearly equal values in the numerator are subtracted and their difference is
lost in rounding, so the computed second slot is mostly noise. **Smaller is not
always better in floating-point arithmetic;** the step must be small enough for the
approximation but large enough for the subtraction to be meaningful. Module 11
meets this again as the CFL condition.

And the speed formula for the thesis's membrane:

```powershell
.\.venv\Scripts\python.exe labs\check_membrane_modes.py
```

Its first two lines print `areal density mu = 0.6216 kg/m^2` and
`wave speed c = 75.04 m/s`, matching A1.

---

Next: [M6. Patterns, still lines, and drum-rim waviness](M06-patterns.md)