# M0. What you need before module 1

This module is a checkpoint, not a lesson. Read it, try the questions, and if
they feel easy you are ready. If any feel shaky, the fix is named next to the
question.

Nothing here is optional. Every one of these five ideas is used in the first
three modules, and a gap in any of them will feel like a wall by module 5.

---

## Names you will meet

The five things on this page, in formal language:

- **Trigonometric identity**: an equation relating sine and cosine that is true
  for every angle.
- **Radian**: an angle measured by arc length rather than degrees.
- **Limit**: the value something approaches as an input approaches a target.
- **Function composition**: feeding one function's output into another.
- **Exponential growth and decay**: a quantity that changes by a fixed
  proportion per unit time.

Plain words used after this box: **angle in radians**, **sum**, **leftover tail**,
**pulling one thing into another**, and "loses a fixed fraction per step".

---

## 1. Angles measured in arc length

A **radian** is the angle you get when you walk one radius along a circle's
edge. Since the whole edge is $2\pi$ radii, a full turn is $2\pi$ radians.

| degrees | radians |
|---|---|
| 0 | 0 |
| 30 | $\pi/6$ |
| 45 | $\pi/4$ |
| 60 | $\pi/3$ |
| 90 | $\pi/2$ |
| 180 | $\pi$ |
| 360 | $2\pi$ |

One full cycle of a sine wave is $2\pi$ radians. A tone at $f$ cycles per second
advances $2\pi f$ radians per second. You will write this as $\omega = 2\pi f$
and call $\omega$ the **angular frequency**. It is the same information as $f$,
just measured in radians instead of cycles.

**Why it matters:** every phase, every delay, and every filter in this course is
written in radians per sample.

---

## 2. The three identities you actually need

You do not need the full wall of trigonometry. You need these, and you need them
without looking them up.

$$\sin^2\theta + \cos^2\theta = 1$$

This is Pythagoras on a circle of radius one. A point at angle $\theta$ sits at
$(\cos\theta, \sin\theta)$, and its distance from the centre is one.

$$\sin(a \pm b) = \sin a\cos b \pm \cos a\sin b$$
$$\cos(a \pm b) = \cos a\cos b \mp \sin a\sin b$$

These are how two waves combine. Every "two waves add up" result in the course
comes from these two lines.

$$\sin\theta \approx \theta \quad\text{and}\quad \cos\theta \approx 1 - \tfrac{1}{2}\theta^2 \quad\text{for small } \theta$$

These are the small-angle approximations. They are how a complicated wave
equation gets simplified into a solvable one. The approximation is good to about
one percent for angles under 0.14 radians, which is eight degrees.

---

## 3. What a limit means, practically

A **limit** is the value a thing settles toward. You rarely need to prove one.
You need to be able to read one.

$$\lim_{\theta \to 0} \frac{\sin\theta}{\theta} = 1$$

Read it as: as the angle shrinks, the ratio of the sine to the angle creeps
toward one. Check it yourself:

| $\theta$ | $\sin\theta$ | $\sin\theta/\theta$ |
|---|---|---|
| 0.5 | 0.4794 | 0.9589 |
| 0.1 | 0.0998 | 0.9983 |
| 0.01 | 0.010000 | 0.99998 |

You will see this limit in module 5, when a curved string is treated as a
straight one over a very short distance.

---

## 4. Feeding one thing into another

**Composition** is just nesting. If $g(x) = x^2$ and $f(u) = \sin u$, then
$f(g(x)) = \sin(x^2)$.

The reason it matters: the wave equation's solution is built from a shape that
gets fed a moving argument. Write a shape $S(u)$, meaning "the height of this
shape at position $u$ along it". Then a wave travelling right at speed $c$ is

$$y(x,t) = S(x - ct)$$

At a fixed time, $x - ct$ slides as you move along $x$, so you see the shape. At
a fixed place, $x - ct$ slides as time passes, so the shape moves past you. This
one line is module 5's central idea.

---

## 5. Growth and decay by a fixed proportion

If a quantity loses the same **fraction** of itself per step, it follows

$$A(n) = A_0 \, r^n$$

where $r$ is what is left after one step. If $r = 0.99$, then 99 percent
survives each step.

Decibels measure this on a compressed scale:

$$\text{level in dB} = 20 \log_{10}\left(\frac{A}{A_0}\right)$$

So a ratio of 0.99 is $20\log_{10} 0.99 = -0.0873$ dB. A ratio of 0.5 is
$-6.02$ dB, which is why people say "half the amplitude is minus six dB".

Two facts you will use constantly:

- **Halving** amplitude costs about 6 dB.
- **Ten times** amplitude is 20 dB.

The reverse direction matters too. To find the ratio from a decibel figure:

$$r = 10^{\,\text{dB}/20}$$

---

## Questions and answers

**Q1.** Convert $72$ degrees to radians.

$\;$

**A1.** $72 \times \pi/180 = 2\pi/5 \approx 1.257$ radians.

$\;$

**Q2.** A tone at 440 Hz. What is its angular frequency?

$\;$

**A2.** $\omega = 2\pi \times 440 \approx 2765$ radians per second.

$\;$

**Q3.** Use the sum formula to expand $\cos(\omega t + \phi)$.

$\;$

**A3.** $\cos(\omega t)\cos\phi - \sin(\omega t)\sin\phi$. This is the form that
shows a tone has an amplitude and a starting offset, and it is how module 2
introduces the complex exponential.

$\;$

**Q4.** Without a calculator, is $\sin(0.05)$ closer to $0.05$ or to
$0.0499$?

$\;$

**A4.** The small-angle value is $0.05$. The true value is
$0.049979\ldots$, so it is closer to $0.0499$ in the second decimal, but the
point is that $0.05$ is already correct to three decimal places. That is how
good the small-angle approximation is.

$\;$

**Q5.** A signal's amplitude falls to 0.7 of its previous value after one
round trip. How many dB is that, and after ten round trips what fraction
remains?

$\;$

**A5.** $20\log_{10} 0.7 = -3.10$ dB per trip. After ten trips,
$0.7^{10} = 0.0282$, so 2.8 percent remains, which is $-31.0$ dB.

$\;$

**Q6.** If $r = 10^{-0.0043}$, what is the loss in dB per step?

$\;$

**A6.** $20\log_{10} r = 20 \times (-0.0043) = -0.086$ dB per step. This is not
a coincidence: it is the per-trip loss that produces roughly $-30$ dB per
second in a loop running 344 trips per second, which is capstone C2.

---

## Numerical sanity check

No lab for this module. But you can check the decibel arithmetic on the spot.
The claim in A6 is used twice later, so verify it:

```powershell
.\.venv\Scripts\python.exe -c "print(20*__import__('math').log10(10**-0.0043))"
```

It prints `-0.086`. Also worth doing once, to build intuition:

```powershell
.\.venv\Scripts\python.exe -c "print([round(20*__import__('math').log10(r),2) for r in (0.9,0.5,0.1,0.01)])"
```

It prints `[-0.92, -6.02, -20.0, -40.0]`. Those four numbers are the ones people
carry in their heads.

---

Next: [M1. From a wobble to a list of numbers](M01-sampling.md)