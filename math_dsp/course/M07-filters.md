# M7. Filters and the delay bookkeeping

**Thesis anchor:** appendix F in full; §3.5; §4.1.3 (rimguide filter); §4.1.4
(loss filter design, equations 4.1.18 to 4.1.24).

## Names you will meet

- **Delay operator**, $z^{-1}$: "hold this for one sample".
- **Transfer function**, $H(z)$: a description of what a system does to each
  frequency.
- **Pole** and **zero**: values that make the response infinite or vanish.
- **Impulse response**: what comes out when you tap the system once.
- **All-pass filter**: changes timing but not loudness.
- **Low-pass filter**: keeps lows, removes highs.
- **Phase delay**: how long a given frequency is held back.
- **Stability**: the property that the output does not run away.

Plain words after this box: **behaviour card**, **runaway point**, **phase-only
gate**, **treble drain**, **hold for one sample**, **tapped once**.

---

## The idea

### The problem: a delay is too blunt

A waveguide is a list. Advancing time by one sample moves the read pointer by one
position. That is called "hold for one sample".

But a drum needs two things a plain whole-sample hold cannot give:

1. **Damping.** Real skin loses energy, and high frequencies lose it faster. A
   plain list never loses anything: the loop would ring forever, which Laird
   points out is "a very unnatural noise for a drumskin."
2. **Lengths that are not whole numbers.** A drum's radius is not a whole number
   of cells, so the round trip is not a whole number of samples. A plain list can
   only hold whole numbers.

Both problems are solved by inserting a small piece of arithmetic into the loop.
That arithmetic is called a filter, and the rest of this module is about how to
describe it without drowning in notation.

### The bookkeeping that makes it easy

Here is the single idea that makes filter analysis tractable, and it is only
bookkeeping.

Write $z^{-1}$ to mean "hold for one sample". Then:

- Holding for two samples is $z^{-1} \cdot z^{-1} = z^{-2}$.
- Holding for zero samples is $1$.
- A signal that is a sum of held versions is an ordinary polynomial
  in $z^{-1}$.

That is it. **Everything becomes algebra**, with $z^{-1}$ behaving like an
ordinary variable that just happens to mean "one sample late".

The formal name for this bookkeeping is given in the box above. In this course we
call the resulting polynomial a **behaviour card**: show it a frequency, it tells
you the gain and the delay.

### Reading a behaviour card

Suppose a system's card is

$$H(z) = \frac{1 + a}{1 + a z^{-1}}$$

What does that mean? Multiply out:

$$\text{output} = (1+a)\,\text{input} - a \cdot (\text{output held one sample})$$

Rearranged:

$$y[n] = (1+a)x[n] - a\,y[n-1]$$

So the card is just a compressed way of writing "take the input, add a bit of
your own previous output, and that is your new output." That is Laird's equation
F.30, and it is the treble drain he puts in the rimguide.

The constant $a$ is the only knob. Its job is to set how much of the previous
output is fed back.

### The runaway point, and why stability is a circle

Feed a system its own output and you have built a loop. The loop multiplies by
some factor each time round. From M3's geometric series, the total of all round
trips is finite only if each round trip loses a little energy.

So the condition is: **the feedback factor must have size less than one.** Laird
writes this as $-1 < a < 1$ and says "there will be only one coefficient that
gives a stable filter, in the range: $-1 < a < 1$."

The general statement, for a system with several feedback paths, is: **every
runaway point must lie strictly inside the unit circle.** A point on the circle
means perpetual oscillation (a perfect tuning fork, which real drums are not); a
point outside means exponential growth, which in audio terms is a loud bang
followed by silence.

Laird uses the circle language for his rotation matrices in §5.2: "The stability
of any matrix can be ensured by distributing the eigenvalues of its coefficients
along the unit circle" (his word for what this course calls stretch factors). Note
the subtle difference. For a lossless rotation he
wants the points **on** the circle, because he wants zero loss. For a lossy
filter he wants them **inside**. Both are deliberate choices, and knowing which
one you want is most of the design.

### Two filters, two jobs

**The treble drain (low-pass).** Card:

$$H(z) = \frac{1+a}{1 + a z^{-1}}, \quad -1 < a < 0$$

With $a$ negative, the gain is one at zero frequency and falls toward zero at the
detail limit. It drains the treble. This is the viscous friction model of §4.1.4:
"the higher frequencies lose energy at a greater rate than the lower
frequencies". Laird cites Morse and Ingard for that physical fact.

**The phase-only gate (all-pass).** Card:

$$H(z) = \frac{a + z^{-1}}{1 + a z^{-1}}, \quad -1 < a < 1$$

Its gain is exactly one at every frequency, no matter what $a$ is. It only
changes timing. That makes it perfect for one job: **making a delay that is not a
whole number of samples.** Laird uses it for fractional delays (§3.3) and for
tuning the rimguide lengths (§4.1.3).

The name is accurate. All frequencies pass at full strength. Nothing is filtered
out. Only the timing is altered.

### Getting the gain out of a card

To find what a card does to a frequency, substitute $z^{-1} = e^{-j\omega}$, where
$\omega$ is the angle advanced per sample (M1, M2).

For the treble drain:

$$H(e^{j\omega}) = \frac{1+a}{1 + a e^{-j\omega}}$$

Split the exponential with M2's Euler formula and take lengths:

$$|H| = \frac{1+a}{\sqrt{1 + 2a\cos\omega + a^2}}$$

This is Laird's equation F.35. It looks like a mess and is one line of algebra:
numerator is real so its length is itself; denominator is a complex number whose
length is the square root of (real part squared plus imaginary part squared).

Two sanity checks you should always do on a gain formula:

- At $\omega = 0$, it should give 1. Check: $1 + 2a + a^2 = (1+a)^2$, so
  $|H| = (1+a)/(1+a) = 1$. Correct: a treble drain passes direct current
  unchanged.
- At the detail limit $\omega = \pi$, it should give the smallest value. Check:
  $\cos\pi = -1$, so the denominator becomes $\sqrt{1 - 2a + a^2} = |1-a|$, and
  $|H| = (1+a)/(1-a)$, which for negative $a$ is less than one. Correct.

![What the two filters do](figures/m7-filters.png)

*Left: the treble drain's gain falls as pitch rises, and steeper for larger $a$.
Middle: the phase-only gate's gain is flat at one for every $a$, which is what
makes it lossless. Right: but its delay can be anything you like, which is why it
is the tool for fractional delays.*

### Designing a filter: work backwards from what you want

Laird does not pick $a$ and see what happens. He decides what decay he wants and
*solves* for $a$. This is the part worth following closely, because it is how
real audio design works.

**Step 1: convert a decay rate in dB/s into a loss per round trip.** A loop
running at pitch $f_0$ goes round $f_0$ times per second. So

$$L_{\text{trip}} = \frac{L}{f_0}\ \text{dB}$$

which is his equation 4.1.19 (he writes $L(\omega)$ and divides by $2\pi$ to get
per-radian, but the logic is identical).

**Step 2: convert to a gain.** From M0:

$$G = 10^{L_{\text{trip}}/20}$$

his equation 4.1.20.

**Step 3: find the $a$ that produces that gain at that frequency.** Set the gain
formula equal to $G$ and solve for $a$:

$$\frac{(1+a)^2}{1 + 2a\cos\omega + a^2} = G^2$$

Multiply out:

$$(G^2 - 1)a^2 + 2(G^2\cos\omega - 1)a + (G^2 - 1) = 0$$

his equation F.42. A quadratic in $a$, with first and last coefficients equal.
From M3's Q6, that symmetry means the two roots are reciprocals, so exactly one
is inside the unit circle. **That is why there is always exactly one stable
choice**, and it is a satisfying thing to understand rather than take on faith.

Apply M2's quadratic formula, keep the root with size below one, and you have
your coefficient.

### The trap: the filter also delays

Here is the mistake almost everyone makes first, and it is instructive.

You choose a filter to give the right damping. You then build a loop of the
length you calculated. But the filter is not just a volume control: it also holds
the signal back a little. So the loop is effectively *longer* than you built it,
and it sings **flat**.

Laird handles this in his equation 4.1.24 by solving for the number of whole
samples *after* knowing the filter's own delay:

$$D = \tau(0) - D_{\text{treble drain}}, \qquad n = \text{largest whole number} \le D - 0.5$$

In plain words: work out how much total round-trip time you need, subtract the
holding-back the filter does for free, and then use whole samples for the rest.

The first-order treble drain's delay at zero frequency is $a/(1+a)$ (his equation
4.1.23), and the general expression is his 4.1.22. Capstone C2 demonstrates the
trap and the fix numerically: the naive build sings 1.57 percent flat, the
corrected build is 0.04 percent sharp, and both then hit the target decay rate to
within 0.06 percent.

**The general lesson.** Whenever you insert a component into a feedback loop, it
changes both gain and timing. Always ask about both. This is the single most
common source of pitch errors in physical modelling.

### The same problem, one dimension up: fractional delay

The phase-only gate solves the "length must be a whole number" problem the same
way. Its delay, at low frequencies, is

$$\text{delay} \approx \frac{1-a}{1+a}\ \text{samples}$$

which is Laird's equation F.1 area (his appendix F.1.2 derives it from the phase
of the card).

So by choosing $a$ anywhere in $(-1, 1)$ you get any delay in $(0, \infty)$.
Combined with one whole sample, that covers every possible length. This is how a
waveguide of "any length" is built, and it is why §3.3 says "a first-order allpass
filter is usually sufficient".

There is a catch Laird mentions in §3.4, worth knowing: **changing $a$ while the
filter is running injects a click.** The filter holds internal state, and changing
its coefficient suddenly makes that state inconsistent. His fix is a warm-up
buffer of six samples, noting that after six samples "the transient caused by a
coefficient change is audibly insignificant". That is a real practical constraint,
and it is why pitch bending on a physical model is harder than it sounds.

### Why two first-order filters are enough

You might expect to need something more sophisticated. Laird uses first-order
filters for everything, and the reason is worth stating: each one provides
**exactly two knobs**, and he needs exactly two behaviours.

- The treble drain: one knob, and it buys both a decay rate *and* the
  frequency-dependent ordering of decays (highs die first). One knob, two useful
  effects, because the shape of the gain curve is fixed by the filter's
  structure.
- The phase-only gate: one knob, and it buys any fractional delay.

Higher-order filters would give more precise control but cost more arithmetic per
sample. For a mesh with thousands of nodes running at 22 kHz, that matters. His
§3.6 notes that filters can be "commuted" (moved around and combined) precisely to
keep the cost down.

---

## Questions and answers

**Q1.** Write the difference equation for $H(z) = (0.6)/(1 - 0.4z^{-1})$. What
does each term mean?

$\;$

**A1.** $y[n] = 0.6x[n] + 0.4y[n-1]$. Take 60 percent of the input, plus 40
percent of the previous output. Since the feedback factor is $+0.4$ (size below
one), it is stable, and the sum of all round trips is $1/(1-0.4) = 1.67$ times
the input.

$\;$

**Q2.** Show that the phase-only gate has gain one at every frequency.

$\;$

**A2.** $|H|^2 = \dfrac{(a + e^{-j\omega})(a + e^{j\omega})}{(1+ae^{-j\omega})(1+ae^{j\omega})}
= \dfrac{a^2 + 2a\cos\omega + 1}{1 + 2a\cos\omega + a^2} = 1$. Numerator and
denominator are literally the same expression, so the ratio is one identically.
That is why it is called all-pass, and it is verified numerically in the lab.

$\;$

**Q3.** A treble drain with $a = -0.5$. What is its gain at $\omega = 0$ and at
$\omega = \pi$?

$\;$

**A3.** At zero: 1 (always, for any $a$). At $\pi$: $(1-0.5)/(1+0.5) = 0.5/1.5 =
0.333$. So the very highest frequency is cut to a third of its amplitude, which is
about $-9.5$ dB. Much of the treble is removed while the bass passes untouched.

$\;$

**Q4.** Why must $|a| < 1$ for the treble drain, and what happens at $a = -1$?

$\;$

**A4.** $|a| < 1$ keeps the runaway point inside the unit circle. At $a = -1$ the
denominator is $1 - z^{-1}$, whose runaway point is at $z = 1$, exactly on the
circle. The system then oscillates forever without decaying, at the detail limit.
In practice the arithmetic saturates and you get a buzzing noise rather than a
clean tone.

$\;$

**Q5.** You want a mode at 344.5 Hz in a 22,050 Hz loop to decay at $-30$ dB/s.
What are the intermediate numbers?

$\;$

**A5.** Rounds per second $= 344.5$. Loss per trip
$= -30/344.5 = -0.0871$ dB. Gain $= 10^{-0.0871/20} = 0.990025$. Then solve the
quadratic with $\omega = 2\pi(344.5)/22050 = 0.0982$ radians, giving
$a = -0.5083$. Capstone C2 confirms this measured decay comes out at $-29.98$
dB/s, which is the design verified.

$\;$

**Q6.** The filter's delay at that setting is 1.0237 samples. If you build a
64-sample loop, what pitch do you actually get, and why?

$\;$

**A6.** The loop is really $64 + 1.0237 = 65.024$ samples long, so it sings at
$22050/65.024 = 339.11$ Hz instead of 344.53. That is 1.57 percent flat, which is
about a quarter of a semitone: audible. This is Laird's equation 4.1.24 in
action, and it is why he solves for the length rather than assuming it.

$\;$

**Q7.** Why does the treble drain make the higher patterns of a drum die first,
and why does that matter?

$\;$

**A7.** Because its gain falls as frequency rises, so each round trip takes a
bigger bite out of a high frequency than a low one. Physically this mirrors
viscous friction. Perceptually it is the difference between a drum and a test
tone: a struck object's brightness fades before its body, and that ordering is a
strong cue that something was hit. Capstone C2's table shows the effect
quantitatively: pattern 1 decays at $-30$ dB/s, pattern 13 at $-2067$ dB/s.

$\;$

**Q8.** Why does Laird keep $a$ in the range where the fractional delay is
between 0.5 and 1.5 samples?

$\;$

**A8.** Because outside that range the phase-only gate's delay becomes very
frequency dependent: it holds different frequencies back by different amounts, and
the waveform distorts. Laird states this in §3.4 as the condition
$-0.5 < a < 0.3$, corresponding to $0.5 < D < 1.5$. By keeping the fractional
part in that band and using whole samples for the rest, he keeps the gate close
to an ideal delay.

$\;$

**Q9.** A student builds a waveguide loop with a treble drain, measures the pitch
as flat, and concludes the wave speed formula must be wrong. What is the better
diagnosis?

$\;$

**A9.** Almost certainly the filter's own delay. The wave speed formula is
exact for the ideal medium; the flatness is a bookkeeping error in the loop. Test:
measure the pitch with $a = 0$ (no damping). If the pitch is then correct, the
filter delay is the culprit. This is exactly the diagnostic Capstone C2 walks
through.

---

## Numerical sanity check

`labs/check_filter_gain.py` verifies four claims:

```
1. all-pass magnitude (should be exactly 1 everywhere)
   a=-0.7  min=1.000000000000  max=1.000000000000
   a=+0.0  min=1.000000000000  max=1.000000000000
   a=+0.7  min=1.000000000000  max=1.000000000000

2. low-pass magnitude: closed form vs evaluated complex response
   worst absolute difference over all tested a: 8.216e-15
```

Twelve decimal places of unity, and fifteen of agreement between the closed
formula and direct evaluation. Those are not approximations agreeing; they are the
same expression written twice.

```
3. coefficient design: ask for a gain at a frequency, read it back
   target 0.90 at    100 Hz -> a=-0.942872  achieved 0.900000  stable=True
   target 0.80 at   1000 Hz -> a=-0.686310  achieved 0.800000  stable=True
```

The design round-trip works exactly: request a gain, solve, evaluate, get the
requested gain. Note how the coefficient changes with frequency: the same 0.9
target needs a much larger $a$ at 100 Hz than at 1000 Hz. That is the treble
drain's shape at work.

```
4. all-pass phase delay really is a fractional delay
   a=-0.5  phase delay at w=0.05: 2.9950   theory (1-a)/(1+a)=3.0000
   a=+0.5  phase delay at w=0.05: 0.3334   theory (1-a)/(1+a)=0.3333
```

The delay tracks the closed form and drifts slightly at higher frequencies, which
is the frequency dependence noted in A8.

---

Next: [M8. The ingredient list](M08-spectra.md)