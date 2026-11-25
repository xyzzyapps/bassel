# M9. Filling in between, and lengths that are not whole numbers

**Thesis anchor:** §3.3 (non-integer length waveguides), §3.4 (time-varying
length), §4.1.3 (rimguides and the delay budget), appendix G (interpolation for
the bearing edge).

## Names you will meet

- **Interpolation**: estimating values between measured points.
- **Deinterpolation**: going the other way, from fine to coarse.
- **Fractional delay filter**: a filter whose only job is to hold a signal back by
  a part of a sample.
- **Phase response**: how much a filter delays each frequency.
- **Transient**: a brief disturbance caused by a sudden change.
- **Warm-up period**: how long a system needs after a parameter change before it
  behaves normally again.

Plain words after this box: **filling in between**, **holding back**,
"coefficient change click".

---

## The idea

### The problem in one example

A drum has radius 0.16 m. Suppose a wave crosses one cell in one sample, and a
cell is 3.4 mm (from M1's Q6). Then the radius holds $160/3.4 = 47.06$ cells.

There is no such thing as 47.06 cells. A mesh has 47 or 48. Either way, the model's
radius is wrong by about a millimetre, which shifts every pitch by a fraction of a
percent. And it gets worse: the *round trip* through the centre is two radii, so
the error doubles, and the pitch error is proportional to the length error. A
tenth-of-a-cell error on a 94-cell round trip is a 0.1 percent pitch error, which
is fine. But getting the radius right to a tenth of a cell requires knowing the
wave speed to a tenth of a percent, which you do not.

Laird's solution is elegant and is worth understanding as a *pattern of thinking*:
instead of making the mesh fit the physical size, add a small piece of timing at
the edge so that the total round trip is right, whatever the mesh's exact
diameter turns out to be.

### Whole samples are the easy part

A delay of 47 samples is trivial: read from 47 places back in the list.

A delay of 47.4 samples is the interesting case. Where do you read? Between
entries 47 and 48.

### Filling in between: the simple version

Take the two neighbours and blend them:

$$y = (1 - f)\,x[n-47] + f\,x[n-48], \qquad f = 0.4$$

This is straight-line interpolation, and it is what you would do with a ruler. It
is also what Laird does in appendix G for the bearing edge: "through linear
interpolation".

It works, and it has a cost you must know about: **it removes treble.** Blending
two neighbouring samples is a form of averaging, and averaging smooths. The
smoothing is mild at low frequencies and severe near the detail limit. So a
straight-line fractional delay acts like a gentle treble drain that you did not
ask for.

For a drum, that is usually acceptable: a small extra treble loss sounds like more
damping, which is physically plausible. For a bright instrument like a
harpsichord, it is not acceptable, which is why the fancier option exists.

### The clever version: hold back without losing anything

The **phase-only gate** from M7 is exactly the tool for this. Its delay is

$$\text{delay} = \frac{1-a}{1+a}$$

and it has gain exactly one at every frequency. So it holds a signal back without
removing any treble.

That is the whole point. **A fractional delay is a timing problem, and a filter
that only affects timing solves it without side effects.** Laird says this
explicitly in §3.3: allpass implementations "have a unity gain response over the
entire frequency range they ensure that this part of the model is energy
conserving."

With this, the recipe for a length of $47.4$ samples is:

1. Hold for 46 whole samples (a list read).
2. Then hold back by 1.4 samples using a gate with $a = (1-1.4)/(1+1.4) = -0.1667$.

Total: $46 + 1.4 = 47.4$. No treble lost.

### Why the delay is restricted to a narrow band

Here is a detail Laird is careful about and most treatments skip.

The gate's delay is only *approximately* independent of frequency. Look at the
numbers from M7's lab:

```
a=-0.5  delay at w=0.05, 0.1, 0.2:  2.9950  2.9802  2.9238
```

The delay is 2.995 samples at low frequency and 2.924 at a higher one. That is a
2.4 percent change across the band. So the gate delays treble slightly less than
bass, which is a mild pitch-dependent effect.

To keep this small, Laird restricts the fractional part to between 0.5 and 1.5
samples, corresponding to $a$ between $-0.5$ and $0.3$. In that range the delay is
nearly flat. Outside it, the frequency dependence grows quickly.

**The practical rule:** the fractional part of a delay should live in
$[0.5, 1.5]$, and the whole-number part absorbs the rest. This is a genuine
engineering constraint and it is why his equation 4.1.24 has that awkward "$-0.5$"
in it:

$$n = \text{largest whole number} \le \tau(0) - D_{\text{treble drain}} - 0.5$$

The $-0.5$ is there to *guarantee* the leftover fractional part is at least 0.5.
It is not arbitrary; it is the constraint popping up in the arithmetic.

### The click problem, and why time-varying lengths are hard

Now the part that catches people out.

Suppose you are modelling a pitch bend, or Laird is modelling a bearing edge that
moves (his §3.4 and §4.2). The delay must change while running. So you change $a$.

But the gate holds internal state: it remembers its previous output. If you change
$a$ suddenly, the remembered value no longer means what it used to, and the filter
briefly produces nonsense. You hear a click.

Laird's fix, from §3.4, is a **warm-up period**. He notes that if $a$ is kept in
$(-0.5, 0.3)$ then the disturbance decays to inaudible within six samples. So:

1. Keep a buffer of the last six input samples.
2. When you change the coefficient, replay those six samples through the filter.
3. By the time the replay finishes, the filter's state has caught up with the new
   coefficient, and the click never reaches the output.

Alternatively, run a second copy of the filter with the new coefficient six samples
ahead, and copy its state across at the right moment. Same idea, different
bookkeeping.

**The general lesson.** Any time you change a parameter of a system with memory,
you must think about what the memory now means. This applies to filters, to
oscillators, to reverbs, and to any model with a state. It is one of the most
common sources of clicks in audio software, and it is entirely avoidable once you
know to look for it.

### Where else filling-in-between appears

Three more places in the thesis, worth noticing so you recognise the pattern:

**Joining two meshes of different density (§6.1.1).** The coarse mesh's nodes are
far apart; the fine mesh's are close. Connecting them requires "some form of
interpolation ... at the low-density surface". Laird uses the simplest kind (each
fine node takes the value of its nearest coarse node, called zero-order
interpolation) and notes that "the wavefronts are non-continuous" as a result,
with improvements left to future work (§8.5).

**Interpolating a wavefront's direction (§5.2.3).** Described as "ideal version"
versus "real version" of a node's connections. Same idea: assume the ideal
(evenly spaced) case for the arithmetic, then correct for the real one.

**The bearing edge (§4.2, appendix G).** Here the geometry itself is interpolated:
the edge's radius varies continuously, and the model finds $b(n+i)$ "through linear
interpolation" (his G.2).

In every case the pattern is: **the ideal mathematics wants a continuum; the model
has a grid; filling in between is the bridge.** Once you see it as one pattern
rather than five techniques, the thesis becomes much easier to follow.

### The cost, honestly

Filling in between is not free. Three costs, all real:

**Arithmetic.** A straight-line blend is two multiplies and an add. A phase-only
gate is two multiplies and an add per sample, *per delay*. In a mesh with
thousands of nodes, that doubles the cost of the delay lines. Laird's §3.6 notes
that filters can be commuted and combined to reduce this.

**Frequency dependence.** Any fractional delay is slightly wrong away from the
frequency it was tuned for. The narrower you keep the fractional part, the smaller
the error, which is why the $[0.5, 1.5]$ rule exists.

**Interaction with damping.** If the loop also has a treble drain, its delay and
the gate's delay both count. The bookkeeping adds up, and forgetting one is the
trap from M7.

---

## Questions and answers

**Q1.** You want a delay of 12.7 samples. What whole part and what gate
coefficient?

$\;$

**A1.** Whole part 11, fractional 1.7. But 1.7 is outside the recommended band
$[0.5, 1.5]$, so better: whole part 12, fractional 0.7. Then
$a = (1 - 0.7)/(1 + 0.7) = 0.3/1.7 = 0.1765$. Total delay
$12 + 0.7 = 12.7$. Which split you choose matters for accuracy.

$\;$

**Q2.** Why does a straight-line blend remove treble?

$\;$

**A2.** Because it averages two neighbouring samples. Averaging is smoothing, and
smoothing is a treble drain by definition. The effect is small at low frequency
and large near the detail limit, where neighbouring samples differ most.

$\;$

**Q3.** The gate has $a = 0$. What is its delay, and what does it do to the
signal?

$\;$

**A3.** Delay $(1-0)/(1+0) = 1$ sample, and gain exactly one. So it is a plain
one-sample hold with no side effects. That is a useful sanity check: at $a = 0$ the
fancy filter reduces to the trivial one.

$\;$

**Q4.** A model's round trip should be 94.3 samples. A treble drain contributes
1.02 samples of delay. How many whole samples should the loop use?

$\;$

**A4.** Needed total minus the drain's free delay: $94.3 - 1.02 = 93.28$. Then
the leftover fractional part must be at least 0.5, so use 92 whole samples and
fractional 1.28. That is Laird's equation 4.1.24 in action. Note that naively
using 93 would leave only 0.28 fractional, outside the good band.

$\;$

**Q5.** Why does changing a filter's coefficient mid-stream cause a click?

$\;$

**A5.** Because the filter's stored state was produced by the old coefficient and
is inconsistent with the new one. The mismatch appears as a sudden jump in the
output, and a jump contains all frequencies, which is what a click is.

$\;$

**Q6.** Explain Laird's six-sample warm-up fix in your own words.

$\;$

**A6.** The inconsistency caused by a coefficient change dies away within about
six samples. So if you keep the last six inputs, change the coefficient, and
replay those six inputs through the filter, by the end of the replay the filter's
state is as if the new coefficient had always been in force. Then you continue
from there, and the click never reaches the listener.

$\;$

**Q7.** Why is linear interpolation's error largest near the detail limit?

$\;$

**A7.** Because linear interpolation assumes the signal is a straight line between
neighbouring samples. Near the detail limit the signal changes a lot from one
sample to the next (that is what "near the detail limit" means), so the
straight-line assumption is at its worst. At low frequencies the signal barely
moves between samples and the straight line is nearly exact.

$\;$

**Q8.** Laird joins a coarse air mesh to a fine skin mesh using the simplest
possible filling-in-between. What does he say the consequence is, and why does he
accept it?

$\;$

**A8.** He says "the wavefronts are non-continuous": the value jumps as you cross
the boundary rather than flowing smoothly. He accepts it because the alternative
costs more computation and the error is a small reflection at the join, which he
measures and finds "very small". Improvements are listed in §8.5 as future work.
That is a defensible engineering trade, and it is good practice to name the
limitation explicitly rather than hide it.

$\;$

**Q9.** A student's drum model sounds right but every pitch is 1.5 percent flat.
They have a treble drain and a fractional delay. Where should they look first?

$\;$

**A9.** Total delay bookkeeping. Add up: whole samples, plus the treble drain's
delay, plus the fractional gate's delay. Compare with the length the pitch
requires. 1.5 percent is exactly the kind of error you get by forgetting a
component that contributes about one sample in a sixty-four-sample loop, which is
what capstone C2 demonstrates.

---

## Numerical sanity check

The fractional delay and its frequency dependence:

```powershell
.\.venv\Scripts\python.exe -c "import numpy as np; a=0.1765; w=np.array([0.05,0.5,1.5,2.5]); H=(a+np.exp(-1j*w))/(1+a*np.exp(-1j*w)); print(np.round(-np.angle(H)/w,4)); print('target', (1-a)/(1+a))"
```

It prints delays around `0.7` at low frequency drifting upward at high frequency,
next to the target `0.7000`. The drift is the frequency dependence discussed in
Q7 and the reason for the $[0.5, 1.5]$ rule.

To see the click problem directly, `labs/check_click.py` measures it. It runs the
gate twice: once with a coefficient that changes partway, once as if the new
coefficient had always applied. The difference between the two runs is exactly the
disturbance, with no signal contaminating it.

```
  samples after switch  relative disturbance
                     0             2.962e-01
                     1             1.481e-01
                     2             7.404e-02
                     3             3.702e-02
                     4             1.851e-02
                     5             9.255e-03
                     6             4.628e-03
                    12             7.231e-05
```

The disturbance **halves every sample**. That is geometric decay, exactly as M3
predicts for a one-value filter, and it explains Laird's six-sample figure: after
six samples the leftover is about half a percent, roughly 46 dB down, which is
quiet enough not to be heard under a drum sound. Not zero, but inaudible.

---

Next: [M10. Networks of junctions](M10-networks.md)