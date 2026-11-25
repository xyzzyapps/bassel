# C2. Capstone: hitting a decay target

**Depends on:** M3, M7, M9.
**Script:** `labs/check_decay.py`
**Thesis anchor:** §4.1.4, equations 4.1.18 to 4.1.24.

## What you are doing

Choose a decay rate: $-30$ dB per second. Build a loop that achieves it. Measure
it. Discover a trap you would otherwise hit, and understand why the thesis has an
extra equation to deal with it.

This capstone is about **design**, not analysis. You decide a behaviour, work
backwards to numbers, and check that the numbers deliver.

---

## The specification

| quantity | value | where it comes from |
|---|---|---|
| sample rate | 22,050 Hz | thesis §4.1.4 |
| wanted pitch | 344.53 Hz | a 64-sample loop round trip |
| wanted decay | $-30$ dB/s | thesis §4.1.4 |

The pitch is not arbitrary: a loop of $L$ samples sings at $f_s/L$, and
$22050/64 = 344.53$.

---

## Step 1: from dB per second to gain per round trip

A loop running at 344.53 Hz goes round 344.53 times per second. To lose 30 dB
over that second, it must lose

$$\frac{-30}{344.53} = -0.0871\ \text{dB per round trip}$$

which is Laird's equation 4.1.19 in different notation. (He writes the loss
per radian and divides by $2\pi$; the logic is the same.)

Convert to a gain using M0's decibel rule:

$$G = 10^{-0.0871/20} = 0.990025$$

So each round trip must keep 99.0025 percent of the amplitude. Equation 4.1.20.

---

## Step 2: from gain to filter coefficient

Set the treble drain's gain formula (M7, his F.35) equal to $G$ at the wanted
pitch, and solve for $a$:

$$\frac{(1+a)^2}{1 + 2a\cos\omega + a^2} = G^2$$

with $\omega = 2\pi \times 344.53/22050 = 0.098175$ radians.

Multiply out, collect, and you get his equation F.42:

$$(G^2-1)a^2 + 2(G^2\cos\omega - 1)a + (G^2-1) = 0$$

Numerically:

$$(-0.01985)a^2 + (-1.99033)a + (-0.01985) = 0$$

Two roots, and from M3's Q6 they are reciprocals, so exactly one is inside the
unit circle. The stable one:

$$a = -0.508338$$

And the design checks out: evaluating the gain formula at this $a$ gives
$0.990025$, exactly the requested value.

---

## Step 3: the trap

Here is where a naive build goes wrong, and it is worth sitting with.

You have $a = -0.508338$. You build a 64-sample loop. You expect 344.53 Hz.

**You get 339.11 Hz.** That is 1.57 percent flat, about a quarter of a semitone.

Why? Because the filter is not only a volume control. It also **delays**. Its
holding-back, at low frequency, is

$$D = -\frac{\angle H}{\omega}$$

Evaluating this at the design frequency gives $D = 1.0237$ samples.

So the loop is not 64 samples long. It is $64 + 1.0237 = 65.024$ samples long,
and $22050/65.024 = 339.11$ Hz.

**This is the single most common error in physical modelling.** Everyone who has
built a waveguide has made it. The lesson is general: **a component inserted into
a feedback loop changes both gain and timing, and you must account for both.**

---

## Step 4: the fix

Solve for the guide length *after* knowing the filter's delay. Laird's equation
4.1.24:

$$n = \text{largest whole number} \le \tau(0) - D_{\text{treble drain}} - 0.5$$

In numbers: the total loop must be $22050/344.53 = 64.000$ samples. Subtract the
filter's 1.0237, giving 62.976. Then the $-0.5$ constraint (M9 explains why it is
there) means we take $n = 62$... but wait, let us redo this carefully.

We want the **total** to be 64.000. The filter supplies 1.0237 for free. So the
list must supply $64.000 - 1.0237 = 62.976$ samples. But a list holds whole
samples, so we need **62 whole samples plus a fractional gate of 0.976**.

The lab's implementation takes the simpler route of using 63 whole samples, giving
a total of $63 + 1.0237 = 64.024$, which sings at 344.40 Hz: an error of 0.04
percent instead of 1.57 percent. That is a 40-fold improvement from one line of
arithmetic.

(Strictly, adding a fractional gate would remove the remaining 0.04 percent, which
is M9's machinery. The point of this capstone is the trap, not the last decimal
place, so the lab stops at whole-sample correction and shows the residual.)

---

## Step 5: measure it

Drive the loop with a tone at the corrected pitch for 0.6 seconds, then let it
ring. Analyse the decaying part with the quadrature method (correlate against sine
and cosine at the mode frequency, take the magnitude, fit a line to its logarithm).

Result:

```
Step 4. Drive the corrected loop and measure what it really does
   measured decay         -29.98 dB/s
   wanted decay           -30.00 dB/s
   error                  -0.06 %
```

Six hundredths of a percent. The design equations are correct, and now you know
that from measurement rather than from trust.

---

## Step 6: the physical payoff

One more table, and it is the reason any of this matters.

```
Step 5. Same filter, several modes. Loss must grow with frequency
    mode  pitch Hz  gain/trip   dB/trip      dB/s
       1     344.4   0.990032   -0.0870     -30.0
       2     688.8   0.961915   -0.3373    -116.2
       3    1033.2   0.920198   -0.7224    -248.8
       5    1722.0   0.817518   -1.7501    -602.7
       8    2755.2   0.669502   -3.4850   -1200.2
      13    4477.2   0.501065   -6.0021   -2067.2
```

Pattern 1 decays at $-30$ dB/s. Pattern 13 at $-2067$ dB/s, nearly seventy times
faster.

**That ordering is the sound of a drum.

![Decay rate rises steeply with pattern number](../figures/c2-decay-ordering.png)

*One knob, thirteen decay rates. The lowest pattern fades over about a second; the
thirteenth dies in milliseconds. Nothing about this ordering was specified: it is
a consequence of the filter's gain falling with frequency.*** When you strike something, the bright
part vanishes in milliseconds and the body rings for a second. A model with
uniform decay would sound like an organ pipe, not a drum. And notice: this ordering
was not designed in. It came free, because the treble drain's gain falls with
frequency, which is what a physical filter does.

This is a good moment to appreciate why Laird's choice of a one-knob filter is
sound engineering. He sets one decay rate and gets the whole frequency ordering as
a consequence of the filter's shape. A more flexible filter would give more
control and cost more arithmetic, and the ordering would not be automatic.

---

## Do it yourself

**Q1.** Redesign for $-60$ dB/s at the same pitch. What is the new coefficient?

$\;$

**A1.** Loss per trip $= -60/344.53 = -0.1741$ dB, gain $= 0.98011$, coefficient
≈ $-0.7297$. The magnitude of $a$ grows as the damping increases, which makes sense:
a bigger coefficient means more feedback cancellation, so more loss per trip.

$\;$

**Q2.** Redesign for $-30$ dB/s but at 1722 Hz (pattern 5). What is the new
coefficient, and why is it so much smaller in magnitude?

$\;$

**A2.** Rounds per second is 1722, so loss per trip is only $-0.01742$ dB and the
gain is $0.998$. Solving gives $a \approx -0.101$. Much smaller, because the loop
goes round five times as often, so each trip needs to lose far less to achieve the
same per-second rate.

$\;$

**Q3.** Why does the measured decay come out at $-29.98$ rather than exactly
$-30.00$?

$\;$

**A3.** Two reasons. First, the whole-sample correction leaves a 0.04 percent pitch
error, so the loop runs at a slightly different frequency than the analysis assumes,
which slightly changes the effective per-trip loss. Second, the analysis window has
finite length and the fit is over a finite set of blocks, so there is measurement
noise. Both are small and both are understood, which is the honest position.

$\;$

**Q4.** A student builds the loop with a 64-sample guide, measures 339 Hz, and
concludes the speed of sound formula is wrong. What test settles it?

$\;$

**A4.** Set $a = 0$, which removes the filter (its delay becomes exactly one sample,
or you can bypass it entirely). Measure the pitch. If it is then correct at 344.53,
the speed formula is fine and the discrepancy was the filter's delay. If it is still
wrong, look at the loop bookkeeping. This is the standard debugging move: **remove the
suspect component and see whether the symptom persists.**

$\;$

**Q5.** Why does Laird put the loss filter in the rimguides rather than inside the
mesh?

$\;$

**A5.** He says it directly: putting it inside the mesh "would make the calculation
of the dispersion error unwieldy". The dispersion analysis of M11 assumes a clean
junction rule; adding a filter to every node would complicate the relation beyond
usefulness. Putting it at the boundary keeps the mesh mathematically tractable and
costs almost nothing, since there are far fewer edge nodes than interior ones.

$\;$

**Q6.** What would the drum sound like if the treble drain had a flat gain instead
of a falling one?

$\;$

**A6.** All patterns would decay at the same rate. The drum would ring with a static
chord that fades evenly, which the ear hears as an artificial, electronic sound. It
is a good demonstration that the *relationship* between decays matters as much as
the rate itself.

---

## What this capstone teaches

Three transferable skills, beyond the arithmetic.

**Work backwards from behaviour.** You started with "this should fade in a second"
and ended with a specific coefficient. Design flows that direction, not from
parameters to behaviour.

**Account for every component in a loop.** Gain and timing both. The trap cost
1.57 percent of pitch, and it is invisible unless you look for it.

**Let the physics do the work.** The frequency ordering of the decays was free. A
well-chosen simple model gives more than its specification asked for.

---

Next: [C3. Capstone: how accurate is a mesh?](C3-mesh-accuracy.md)