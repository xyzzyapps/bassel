# M2. The complex exponential, or the most useful arrow in mathematics

**Thesis anchor:** appendix B.1 (trigonometric forms of complex exponentials),
appendix B.2 (solving a quadratic).

## Names you will meet

- **Complex number**: a pair of numbers, written $a + bj$, where $j^2 = -1$.
- **Imaginary unit**, $j$: the thing whose square is minus one. (Engineers use
  $j$ because $i$ is already taken by current; mathematicians write $i$.)
- **Modulus**: the length of the arrow, written $|z|$.
- **Argument** or **phase**: the angle of the arrow, written $\arg z$.
- **Complex conjugate**: the mirror image across the horizontal axis, $a - bj$.
- **Euler's formula**: $e^{j\theta} = \cos\theta + j\sin\theta$.
- **Roots of unity**: the angles that divide a full turn into equal parts.

Plain words used after this box: **arrow**, **length**, **angle**, and
"the spinning arrow".

---

## The idea

### Why we bother

You already know that a tone is a wobble with three properties: a pitch, a
loudness, and where in its cycle it happened to start. Three numbers to keep
track of, and they behave awkwardly. Adding two tones means adding two sines,
which needs the sum formulas from M0, which is easy to get wrong.

Complex numbers collapse those three properties into **one** object: an arrow
with a length and an angle. The length is the loudness. The angle is the
starting position. And adding two of them is just adding two vectors, which is
easy and hard to get wrong.

That is the entire motivation. Everything else is bookkeeping.

### A complex number is a point on a plane

Write a complex number as $z = a + bj$. That is the point at horizontal position
$a$ and vertical position $b$. Nothing mysterious: it is a pair of numbers with
an arithmetic that happens to be useful.

- Its **length** is $|z| = \sqrt{a^2 + b^2}$, by Pythagoras.
- Its **angle** is $\arctan(b/a)$, adjusted for which quadrant it is in.

And in the other direction, if you know the length $A$ and the angle $\theta$:

$$z = A(\cos\theta + j\sin\theta)$$

### The magic: the spinning arrow

Now here is the fact that makes this worth learning. Define

$$e^{j\theta} = \cos\theta + j\sin\theta$$

This is **Euler's formula**. It says: the exponential of an imaginary number is
a point on the unit circle, at angle $\theta$.

So $e^{j\theta}$ is an arrow of length one, pointing at angle $\theta$. As
$\theta$ grows, the arrow spins. At $\theta = 0$ it points right. At
$\theta = \pi/2$ it points up. At $\theta = \pi$ it points left. At
$\theta = 2\pi$ it is back where it started.

And $A e^{j\theta}$ is the same arrow, scaled to length $A$.

![The spinning arrow and its two shadows](figures/m2-arrows.png)

*Left: the arrow $e^{j\theta}$ at four angles, always length one. Right: a real
tone is that arrow spinning, and the sound you hear is only its horizontal
shadow. The vertical shadow is the part the ear never receives.*

**This is the single most useful object in signal processing.** A tone is a
spinning arrow. Its length is the amplitude, its angle is the phase, and its
rotation rate is the frequency. Everything in modules 7, 8, and 12 is a
consequence of that sentence.

### Why "complex" is a bad name

Nothing about $a + bj$ is complicated. It is two ordinary numbers with a rule
for multiplying them. If they had been called "two-part numbers" or "arrow
numbers", generations of students would have had less trouble.

The rule for multiplication is worth knowing because it does something
geometrically beautiful: **multiplying two arrows multiplies their lengths and
adds their angles.**

$$A e^{j\alpha} \cdot B e^{j\beta} = AB \, e^{j(\alpha + \beta)}$$

Check it with the angle-addition formulas from M0 and it falls out immediately.

Why should you care? Because a delay of one sample is "multiply by an arrow of
length one, pointing backwards". So delay becomes multiplication, and a chain of
delays becomes a product of arrows. That is module 7, and it is why filters are
so easy to analyse.

### The mirror: conjugation

The **conjugate** of $a + bj$ is $a - bj$. Geometrically it reflects the arrow
across the horizontal axis, so it has the same length and the opposite angle.

It matters because of this:

$$z \cdot \bar{z} = a^2 + b^2 = |z|^2$$

a real number. So conjugates are how you extract a length from a complex
expression. If you ever have a ratio of complex things and want its size,
multiply top and bottom by the conjugate of the bottom.

### Solving quadratics, including the ones that used to be "impossible"

Laird needs this constantly, because filter design produces quadratics and only
one root is usable.

$$ax^2 + bx + c = 0 \quad\Longrightarrow\quad x = \frac{-b \pm \sqrt{b^2 - 4ac}}{2a}$$

Nothing new so far. The new part is what happens when $b^2 - 4ac$ is negative.
Write it as $-D$ with $D > 0$. Then $\sqrt{-D} = j\sqrt{D}$, and the two roots
are complex conjugates of each other.

Whether the roots are real or complex tells you something physical. In filter
terms (module 7): real roots mean the filter is sluggish and cannot ring;
complex roots mean it can oscillate. The drum needs the second kind.

### Roots of unity: dividing a circle fairly

Consider $z^N = 1$. There are $N$ solutions, evenly spaced around the circle:

$$z = e^{j 2\pi k / N}, \quad k = 0, 1, \ldots, N-1$$

For $N = 4$: the four points are $1$, $j$, $-1$, $-j$, which is right, up, left,
down.

This is exactly what module 12 needs. Laird rotates a wave within a mesh by
placing numbers like these on a circle and reading them off in order. The reason
he uses roots of unity is that they all have length one, so the rotation loses
no energy. He says it directly: stability is "ensured by distributing the
eigenvalues of its coefficients along the unit circle." (His word for stretch
factor is eigenvalue.)

### The two identities that save the most work

From Euler's formula plus its conjugate:

$$\cos\theta = \frac{e^{j\theta} + e^{-j\theta}}{2}, \qquad \sin\theta = \frac{e^{j\theta} - e^{-j\theta}}{2j}$$

These turn trigonometry into algebra. When a module has a messy sine multiplied
by a cosine, these two lines convert it into four exponentials that multiply
trivially. You will use them in module 8 to understand why a taper reduces
smearing, and in module 7 to get a filter's gain as a plain formula.

---

## Questions and answers

**Q1.** Compute $(3 + 4j)$'s length and angle.

$\;$

**A1.** Length $\sqrt{9+16} = 5$. Angle $\arctan(4/3) = 0.927$ radians, or 53.1
degrees. Notice the length came out a whole number; that is the classic
3-4-5 triangle, and it is why the number 5 appears so often in examples.

$\;$

**Q2.** What is $j^2$, $j^3$, $j^4$?

$\;$

**A2.** $j^2 = -1$, $j^3 = -j$, $j^4 = 1$. Then it repeats. So powers of $j$
cycle with period four, which is just the arrow rotating a quarter turn each
time.

$\;$

**Q3.** Multiply $2e^{j\pi/6}$ by $3e^{j\pi/3}$.

$\;$

**A3.** $6e^{j\pi/2} = 6j$. Lengths multiplied ($2 \times 3 = 6$), angles added
($\pi/6 + \pi/3 = \pi/2$). The answer points straight up with length 6.

$\;$

**Q4.** Solve $x^2 + 2x + 5 = 0$.

$\;$

**A4.** Discriminant $4 - 20 = -16$, so $\sqrt{-16} = 4j$. Then
$x = (-2 \pm 4j)/2 = -1 \pm 2j$. Two conjugate roots. Physically (module 7):
this describes something that rings at a rate set by the imaginary part while
decaying at a rate set by the real part. The real part $-1$ is the decay; the
imaginary part $2$ is the ringing.

$\;$

**Q5.** Show that $e^{j\theta}$ times its conjugate is one.

$\;$

**A5.** $( \cos\theta + j\sin\theta)(\cos\theta - j\sin\theta)
= \cos^2\theta + \sin^2\theta = 1$, using M0's Pythagorean identity. So
conjugation leaves the length alone and flips the angle, which is why a
conjugate pair always multiplies to a real number.

$\;$

**Q6.** Write $\cos(3\theta)$ in terms of $e^{j\theta}$.

$\;$

**A6.** $\cos(3\theta) = \frac{1}{2}(e^{3j\theta} + e^{-3j\theta})$. Notice it is
just the same formula with the angle tripled. This is the kind of substitution
that makes trigonometric identities mechanical: write everything as
exponentials, multiply, read back.

$\;$

**Q7.** What are the cube roots of one?

$\;$

**A7.** $e^{j0} = 1$, $e^{j2\pi/3} = -0.5 + 0.866j$, and
$e^{j4\pi/3} = -0.5 - 0.866j$. Three points evenly spaced on the unit circle.
Add all three and you get zero, which is a general fact about roots of unity and
is why Laird's rotation matrices conserve energy.

$\;$

**Q8.** Laird's equation 5.2.6 uses stretch factors $[1, e^{j\alpha}, e^{-j\alpha}]$
for a three-port rotation. What is the length of each, and what does that tell
you about the rotation?

$\;$

**A8.** All three have length one. So each frequency component comes out with
its original size, only its angle changed. A rotation that preserves every
length is one that neither adds nor removes energy; it just turns. That is
exactly what a lossless diffusion should do, and it is why the roots of unity
were chosen.

---

## Numerical sanity check

The key claim, that $e^{j\theta}$ traces a unit circle, is easy to confirm. Run:

```powershell
.\.venv\Scripts\python.exe -c "import cmath; print([round(abs(cmath.exp(1j*t)),12) for t in (0.1,1.0,2.5,3.0)])"
```

It prints a list of ones. The length never changes no matter the angle, which is
the property module 12 uses for lossless rotation.

For the quadratic roots that appear in filter design:

```powershell
.\.venv\Scripts\python.exe -c "import numpy as np; print(np.roots([1,2,5]))"
```

It prints `[-1.+2.j -1.-2.j]`, confirming A4: decay in the real part, ringing in
the imaginary part.

---

Next: [M3. Series and the leftover tail](M03-series.md)