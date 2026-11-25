# M6. Patterns, still lines, and drum-rim waviness

**Thesis anchor:** §4.1.1 (the modes of an ideal circular membrane), appendix
B.6 (the drum-rim waviness function), Table 4.1 and Table 4.2.

## Names you will meet

- **Separation of variables**: guessing that a shape in space times a wobble in
  time solves the equation.
- **Eigenvalue problem**: finding the shapes a thing naturally falls into.
- **Bessel's equation**: the equation a circular membrane's radial profile obeys.
- **Bessel function of the first kind**, $J_m$: the drum-rim waviness shape.
- **Gamma function**: the factorial, smoothed to non-whole numbers.
- **Root**, $j_{mn}$: a place where the drum-rim waviness crosses zero.

Plain words after this box: **pattern**, **still line**, **still ring**,
**drum-rim waviness**, and **crossing**.

---

## The idea

### What a pattern is

Strike a drum. It does not move randomly. It settles into a small number of
distinct shapes, each wobbling at its own steady pitch. Touch the skin at the
right place and you can feel one of them: a shape with a line across it that does
not move at all, while the two halves flap in opposite directions.

Those shapes are **patterns**. Each pattern has:

- a shape, fixed in space;
- a pitch, at which the whole shape breathes in and out;
- **still lines** and **still rings**, where the skin never moves.

Laird's Table 4.2 lists the pitches of the first seven patterns of a particular
membrane. Getting those numbers right is the test of whether a model is any
good, and it is what capstone C1 checks.

### Why shapes exist at all

Here is the argument, and it needs no heavy machinery.

Suppose the drum is wobbling in a single steady pattern. Then the shape in space
does not change; only its size goes up and down. So the displacement is

$$y(x, y, t) = \text{shape}(x,y) \times \text{wobble}(t)$$

Plug that into the wave equation. The left side gives
$\text{shape} \times \text{wobble}''$. The right side gives
$\text{curviness of shape} \times \text{wobble}$. Divide both sides by
$\text{shape} \times \text{wobble}$ and the variables separate:

$$\frac{\text{wobble}''}{\text{wobble}} = c^2 \frac{\text{curviness of shape}}{\text{shape}}$$

The left side depends only on time; the right side only on position. Two things
that depend on different variables and are always equal must both equal a
constant. Call it $-\omega^2$.

Now you have two ordinary problems instead of one hard one:

- **Time:** $\text{wobble}'' = -\omega^2\,\text{wobble}$, whose solution is a
  sine at pitch $\omega$. This is where the pitch comes from.
- **Space:** curviness of shape $= -(\omega^2/c^2)\times$ shape. This is where
  the shape comes from.

This trick of splitting the problem is the reason the whole subject of patterns
exists. It converts one impossible problem into two easy ones. The
space problem is a search for the special shapes that satisfy it. Only
special shapes work, and they are the patterns.

### The straight case first, so you can see it

Take a string of length $L$ clamped at both ends. The space problem becomes: a
shape whose curviness is a negative multiple of itself, and which is zero at both
ends.

Sines satisfy exactly that. $\sin(kx)$ has curviness $-k^2\sin(kx)$. It is zero
at $x = 0$ automatically, and at $x = L$ when $kL = \pi, 2\pi, 3\pi,\ldots$

So the shapes are $\sin(n\pi x/L)$ and the pitches are proportional to
$n$: a fundamental, then exactly twice, three times, four times. That is why a
guitar string's overtones are the harmonic series, and why a string sounds
musical.

### Now bend the string into a circle

A drumskin is a circle. The same argument applies, but "curviness" now includes
going around, and the shapes must close up smoothly when you come back to where
you started.

Two families of patterns appear:

- **Still lines** radiating from the centre, like the spokes of a wheel. The
  count is called $m$. With $m$ still lines, the skin is divided into $2m$ wedges
  that alternate up and down. So $m = 0$ means no still lines and the whole skin
  breathes together; $m = 1$ means one still diameter through the middle, and the
  two halves flap opposite ways; $m = 2$ gives a cross of two still diameters,
  and four quadrants alternating.
- **Still rings** at fixed distances from the centre, like the rings of a target.
  The count is called $n$ (counting the clamped rim itself as the outermost).

Combining them, a pattern is labelled $(m, n)$. Laird's Table 4.2 lists them in
order of pitch: $(0,1)$, $(1,1)$, $(2,1)$, $(0,2)$, $(3,1)$, $(1,2)$, $(4,1)$.

![Four membrane patterns](figures/m6-patterns.png)

*Four patterns of a clamped circular membrane, computed from the drum-rim
waviness. Red and blue are the two opposite directions of displacement. Look for
the still lines (where the colour changes sign) and the still rings.*

Notice something already. The order is not simply by $m$ or by $n$. The $(0,2)$
pattern, which has no still lines but two still rings, comes in between $(2,1)$
and $(3,1)$. That interleaving is what gives a drum its characteristic
inharmonic sound: the pitches are not neat multiples of each other. That is also
why a drum goes "boing" rather than "ding".

### From the centre outward: drum-rim waviness

Here is the part that needs a new function, and it is the only genuinely new
mathematical object in the course.

Stand at the centre of the drum and walk outward along one of the wedges. How
does the skin's displacement change as you go?

For a string it was a sine. For a circle it is not, because the geometry is
different: a wave spreading out from a point has less room as it goes inward and
more as it goes outward, so the shape is squeezed near the centre.

The shape that satisfies the circular space problem is the **drum-rim
waviness**, written $J_m(u)$, and its more formal name is given in the box at the
top of this module. Think of it as "the sine of a circle": it wobbles, it crosses
zero, and its wobbles get closer together as you move outward.

Its definition is a series (appendix B.6):

$$J_m(u) = \sum_{k=0}^{\infty} \frac{(-1)^k}{k!\,\Gamma(k+m+1)}\left(\frac{u}{2}\right)^{2k+m}$$

Do not be alarmed. Read it structurally:

- It starts at a definite value and wobbles.
- Every other term is negative, which is what makes it cross zero.
- The factorial in the denominator crushes the later terms, so it converges fast.
- The $\Gamma$ is only there because $k+m+1$ is not a whole number when $m$ is a
  fraction; for whole $m$ it is just a factorial in disguise. Laird uses only
  whole $m$, so you can read $\Gamma(k+m+1)$ as $(k+m)!$ throughout.

The three properties you actually need:

1. $J_0(0) = 1$. At the centre the skin moves by the full amount of the pattern.
2. $J_m(0) = 0$ for $m \ge 1$. A pattern with still lines has to have zero
   displacement at the very centre, because all the still lines meet there.
3. The shape crosses zero at particular places. Those crossings are the still
   rings.

### The crossings give the pitch

The rim of the drum is clamped, so the displacement must be zero there. Therefore
the rim must sit exactly on a crossing of the drum-rim waviness.

Suppose you are looking at pattern $(m,n)$. Then at the rim radius $r$, the
argument must be at the $n$-th crossing. If that crossing is called $j_{mn}$,
then

$$\text{argument at rim} = \frac{\omega}{c}r = j_{mn}
\quad\Longrightarrow\quad
\omega = \frac{j_{mn}c}{r}$$

and dividing by $2\pi$ to get cycles per second:

$$f_{mn} = \frac{j_{mn}\,c}{2\pi r}$$

which is Laird's equation 4.1.1 exactly.

That is the whole derivation. **The pitch is set by where the drum-rim waviness
crosses zero, scaled by the wave speed and the radius.** No new physics; just
"the edge cannot move, so it must be on a crossing".

The first few crossings, for reference:

| $m$ | first few $j_{mn}$ |
|---|---|
| 0 | 2.405, 5.520, 8.654, 11.79 |
| 1 | 3.832, 7.016, 10.17, 13.32 |
| 2 | 5.136, 8.417, 11.62, 14.80 |
| 3 | 6.380, 9.761, 13.02, 16.22 |
| 4 | 7.588, 11.06, 14.37, 17.62 |

You can check the pattern of behaviour. The first crossing gets larger as $m$
grows, which makes sense: more still lines means the shape has to work harder
near the centre, so the first crossing is pushed outward. And within a fixed $m$,
the crossings move apart by roughly $\pi$, which is the "sine of a circle"
settling into regular wobbles once you are well away from the centre.

![Drum-rim waviness and the resulting pitch ratios](figures/m6-waviness.png)

*Left: the drum-rim waviness for orders 0, 1 and 2, with its crossings marked.
Right: the pitch of each pattern relative to the lowest. The dotted lines are
whole multiples, where a string's overtones would sit. A drum's patterns ignore
them, which is why it does not sound like a note.*

### Does this match a real drum?

Laird's Table 4.1 gives the membrane's properties: radius 0.16 m, areal density
0.6217 kg/m², tension 3500 N/m. From M5:

$$c = \sqrt{\frac{3500}{0.6217}} = 75.04\ \text{m/s}$$

Then pattern $(0,1)$:

$$f_{01} = \frac{2.4048 \times 75.04}{2\pi \times 0.16} = 179.5\ \text{Hz}$$

And Table 4.2 says 179.5 Hz. Pattern $(1,1)$:

$$f_{11} = \frac{3.8317 \times 75.04}{1.0053} = 286.0\ \text{Hz}$$

Table 4.2 says 285.4 Hz. Capstone C1 works through all seven and finds agreement
within 0.2 percent.

**One warning about the scan.** The thesis PDF's text layer reads that first
entry as `1179.5`. That is an OCR artefact: a stray `1` has been glued onto the
front. The value must be 179.5, because it is the lowest pattern, and no other
entry is anywhere near 1000 Hz. The lab confirms 179.5. If you see `1179.5`
quoted anywhere, it is a scanning error, not physics.

### Why drums sound like drums

One last observation that ties back to the earlier modules.

A string's pitches are $1, 2, 3, 4,\ldots$ times the fundamental. The ear reads
that as one note with a rich colour.

A drum's pitches are in the ratio $1 : 1.59 : 2.14 : 2.30 : 2.65 : 2.92 : 3.16$.
Those are not whole-number multiples. The ear cannot fuse them into one note, so
it hears a thump with a spread of pitches. That is the sound of a drum, and it
comes entirely from the irregular spacing of the crossings of the drum-rim
waviness.

Laird notes the model reproduces this well enough to "give the impression of a
kettledrum". Getting a convincing drum is not about perfect accuracy; it is about
getting the *relationships* between those pitches right.

---

## Questions and answers

**Q1.** How many still lines and how many still rings does pattern $(2,1)$ have?

$\;$

**A1.** Two still lines (so four wedges) and one still ring, which is the clamped
rim itself. The "1" in the second position always refers to the rim, so $(m,1)$
patterns have no interior still rings.

$\;$

**Q2.** Why must $J_m(0) = 0$ for $m \ge 1$?

$\;$

**A2.** All $m$ still lines meet at the centre. A point lying on a still line
cannot move. So the displacement at the centre must be zero for any pattern with
still lines through the centre.

$\;$

**Q3.** A membrane has $c = 75$ m/s and $r = 0.16$ m. Compute $f_{21}$ using
$j_{21} = 5.1356$.

$\;$

**A3.** $f = 5.1356 \times 75.04/(2\pi \times 0.16) = 385.4/1.0053 = 383.3$ Hz.
Table 4.2 lists 384.1 Hz, a 0.2 percent difference which comes from rounding in
the thesis's own intermediate values.

$\;$

**Q4.** Why does doubling the radius halve the pitch?

$\;$

**A4.** Because the rim must still be on a crossing, but now the crossing is
further out. The argument at the rim is $\omega r/c$, and holding that fixed while
doubling $r$ requires halving $\omega$. Physically: a bigger drum takes longer
for a wave to cross, so it repeats less often per second. This is why bass drums
are large.

$\;$

**Q5.** Give the ratio $f_{11}/f_{01}$ from the crossings, and say what it means.

$\;$

**A5.** $3.8317/2.4048 = 1.593$. So the second pattern is about a perfect fifth
plus a bit above the first. Not a whole-number ratio, which is exactly why a drum
does not sound like a single note. The interval is close to a fifth, which is why
the first two patterns of a timpani sound vaguely harmonious while the rest do
not.

$\;$

**Q6.** Sketch why a pattern with more still lines tends to have a higher first
pitch.

$\;$

**A6.** More still lines means more places forced to zero, which means the shape
must turn over more times across the same radius. Turning over more often in the
same space means a shorter effective wavelength, and shorter wavelength means
higher pitch. The table confirms it: first crossings climb $2.405, 3.832, 5.136,
6.380, 7.588$ as $m$ goes $0, 1, 2, 3, 4$.

$\;$

**Q7.** In the drum-rim waviness series, why does the factorial in the
denominator make it converge quickly?

$\;$

**A7.** Because factorials grow far faster than powers. At $k = 10$ the
denominator carries $10! = 3.6$ million while the numerator's power is only
$(u/2)^{20}$. For any reasonable $u$ the later terms are crushed to nothing. In
practice a dozen terms give full double precision for the ranges used here.

$\;$

**Q8.** Why is $\Gamma$ mentioned at all if whole $m$ makes it a plain
factorial?

$\;$

**A8.** Because the general formula must also work for non-whole orders, which
appear in other problems (and in the half-integer orders that describe spherical
waves). Laird's membranes only need whole $m$, so the $\Gamma$ is doing no work in
his equations. It is there because the formula is quoted in its general form in
appendix B.6.

---

## Numerical sanity check

Capstone C1 is the full check, but you can verify the key pieces immediately.

The drum-rim waviness starts at one and crosses zero where it should:

```powershell
.\.venv\Scripts\python.exe -c "from scipy.special import jv, jn_zeros; print(jv(0,0.0), jv(0,1e-6), jn_zeros(0,3), jv(1,0.0))"
```

It prints `1.0 1.0 [2.40482556 5.52007811 8.65372791] 0.0`. So $J_0$ starts at
one, and its first three crossings are the values used in the table. And $J_1$
starts at zero, confirming A2.

The full pitch table, against the thesis:

```powershell
.\.venv\Scripts\python.exe labs\check_membrane_modes.py
```

```
areal density mu = 0.6216 kg/m^2
wave speed c     = 75.04 m/s

  mode  root j_mn     f (Hz)   thesis  error %
  01        2.4048     179.50    179.5     -0.00
  11        3.8317     286.00    285.4      0.21
  21        5.1356     383.33    384.1     -0.20
  02        5.5201     412.03    412.8     -0.19
  31        6.3802     476.22    475.7      0.11
  12        7.0156     523.65    524.1     -0.09
  41        7.5883     566.40    566.5     -0.02
```

Every column agrees to better than a quarter of one percent. The leftover
differences come from rounding in the thesis's own hand arithmetic, not from any
modelling error, since an ideal membrane's pitches are exactly
$j_{mn}c/(2\pi r)$.

That is the strongest kind of confirmation available: a formula derived from
geometry alone predicts seven measured numbers.

---

Next: [Capstone C1](capstones/C1-membrane-pitches.md), then
[M7. Filters](M07-filters.md)