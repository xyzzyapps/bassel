# M1. From a wobble to a list of numbers

**Thesis anchor:** Laird §3.2, equations 3.2.1 and the surrounding paragraph.

## Names you will meet

- **Sampling**: measuring a continuous signal at regular instants.
- **Sample rate**, $f_s$: measurements per second, in hertz.
- **Nyquist frequency**: half the sample rate, the highest frequency that
  survives sampling.
- **Aliasing**: a frequency above the Nyquist limit appearing as a lower one.
- **Band-limiting**: removing frequencies above the Nyquist limit before
  sampling.
- **Discrete time**: time indexed by whole numbers, $n = 0, 1, 2, \ldots$

Plain words used after this box: sample, sample rate, **detail limit**,
**impostor pitch**, and "removing the fast stuff first".

---

## The idea

### Sound is a wobble that never stops

A drum produces a pressure wobble. At your ear the pressure goes up and down,
tens or hundreds of times per second, continuously. There is no smallest unit of
time in that description; the pressure has a value at every instant.

A computer cannot store that. It can store a list.

### So we look through a slot, many times a second

Imagine opening a window for an instant, writing down the pressure, closing it,
waiting, then opening it again. Do that 44,100 times a second and you have a
**sample rate** of 44,100 Hz. The list of numbers is all the computer ever
knows.

The question that governs this entire course is: **what did we lose by looking
only sometimes?**

### The answer is: we lost everything above a limit

Here is the surprising part. If a wobble is built only from frequencies below
half the sample rate, then the list of samples contains the wobble *completely*.
You can reconstruct the original exactly. Nothing is lost. That is a remarkable
theorem and it is the foundation of all digital audio.

But if the wobble contains a frequency above half the sample rate, something
worse than loss happens. That frequency comes back **disguised as a lower one**.

Half the sample rate is called the **detail limit**. At 44,100 samples per
second, the detail limit is 22,050 Hz, which is above the range of human
hearing, which is why the standard works.

### Why the disguise is unavoidable

A sample at the detail limit fires exactly twice per cycle. Push the frequency a
little higher and the samples land slightly later in each cycle. But "slightly
later in the cycle" is exactly what a slightly *lower* frequency looks like too.

Concretely: at 1,000 samples per second, a 900 Hz tone and a 100 Hz tone produce
**identical samples**. Not similar. Identical. Here they are:

```
true 900 Hz:  +1.0000 +0.8090 +0.3090 -0.3090 -0.8090 -1.0000 ...
true 100 Hz:  +1.0000 +0.8090 +0.3090 -0.3090 -0.8090 -1.0000 ...
```

Difference: $3 \times 10^{-15}$, which is rounding noise. No amount of clever
processing can separate them, because there is nothing to separate. The
information was destroyed when we looked.

This is **impostor pitch**.

![A fast tone and a slow tone producing identical samples](figures/m1-impostor.png)

*The left panel shows two very different tones. The black dots are the samples,
and both tones pass through exactly the same ones. The right panel is the
difference between the two sample lists: at machine-rounding level, zero.*

### The cure is to remove the fast stuff first

If you cannot tell a 900 Hz tone from a 100 Hz tone once sampled, the only
defence is to make sure the 900 Hz tone is not there in the first place. So
before sampling, you pass the signal through a treble drain (a low-pass filter)
that cuts everything above the detail limit.

That is **band-limiting**, and it is what Laird's sentence means:

> "At each discrete point the information yielded is accurate, provided the
> travelling wave shapes are initially bandlimited to less than half the
> sampling frequency."

Nothing profound is being smuggled in. He is saying: the numbers are only
trustworthy if you promised not to ask them to represent impossibly fast
wobbles.

### Once sampled, the wave equation becomes a shift

This is the payoff, and it is why Laird's method works at all.

In continuous time, a wave travelling right has the form

$$y(x, t) = S(x - ct)$$

where $S$ is the shape and $c$ the speed. If we now only look at positions
spaced one step apart and times spaced one sample apart, then a wave that moves
one step per sample has

$$y(n, m) = S(n - m)$$

where $n$ counts samples and $m$ counts steps. Look at that: **the wave is now
just a list being read at an offset.** Moving one step is the same as going back
one entry in the list.

Laird writes this as

$$y(t_n, x_m) = y^{+}(n - m) + y^{-}(n + m)$$

which says: the wobble at position $m$ and time $n$ is one shape read backwards
in the list (travelling right) plus another read forwards (travelling left).

The whole digital waveguide idea is hidden in that line. A wave moving through
space is a delay line. Advancing time by one sample shifts the read pointer by
one entry. That is why a waveguide costs almost nothing to run: it is a list and
a pointer.

### The price: only whole steps

A delay line holds whole entries, so it can only represent positions that are a
whole number of steps apart. But a drum's radius is not a whole number of
anything. So a real model needs **filling in between** measured points.

That is module 9's subject, and it is where a lot of the thesis's difficulty
comes from. For now, the important thing is that the problem has been located
precisely.

---

## Questions and answers

**Q1.** A recording uses a sample rate of 8,000 Hz. What is the detail limit,
and can it carry a 4,000 Hz tone?

$\;$

**A1.** Detail limit is 4,000 Hz. A tone exactly *at* the limit is the
degenerate case: it fires twice per cycle, so its samples are all at the same
two values and its phase is ambiguous. In practice you keep well below. A
3,900 Hz tone is fine; a 4,100 Hz tone becomes an impostor at 3,900 Hz.

$\;$

**Q2.** At 1,000 samples per second, a 750 Hz tone appears as what frequency?

$\;$

**A2.** $1000 - 750 = 250$ Hz. Check: the fold is symmetric about the detail
limit of 500 Hz, so a tone 250 above the limit lands 250 below it.

$\;$

**Q3.** Why does raising the sample rate help accuracy, beyond just allowing
higher pitches?

$\;$

**A3.** Two reasons. First, the detail limit rises, so more of the real signal
survives. Second, and more relevant to Laird, the *step size* shrinks. Each
delay entry corresponds to a physical distance $c/f_s$, so a higher $f_s$ means
finer spatial resolution and less error from representing a curved boundary as a
jagged line of whole steps. He says this explicitly in §3.3: increasing the
sample rate "decreases each delay's spatial distance, effectively enhancing the
model's resolution", at a computational cost.

$\;$

**Q4.** In Laird's equation 3.2.1, what does the subscript-plus versus
subscript-minus mean?

$\;$

**A4.** Plus is a shape travelling to the right; minus travels to the left. They
are two separate delays being read in opposite directions. Add them and you get
the actual displacement. This is the discrete version of d'Alembert's 1747
result, which module 5 derives properly.

$\;$

**Q5.** If a waveguide is 64 entries long and the sample rate is 22,050 Hz, how
long does a wave take to make one round trip, and what pitch does that loop
sing at?

$\;$

**A5.** One round trip is 64 samples, which is $64 / 22050 = 2.902$ ms. A loop
that returns to itself sings at the rate it goes round:
$1 / 0.002902 = 344.5$ Hz. That is exactly the pitch used in capstone C2.

$\;$

**Q6.** A model runs at 22,050 Hz. Its highest usable spatial detail is one step.
What physical distance is that, for a wave speed of 75 m/s?

$\;$

**A6.** Each step is $c / f_s = 75 / 22050 = 3.4$ mm. So the finest detail the
model can show is about a third of a centimetre. For a drum of radius 16 cm,
that is about 47 steps across the radius, which is the kind of number that
appears in Laird's mesh examples.

---

## Numerical sanity check

Run `labs/check_sampling.py`. It prints:

```
sample rate 1000 Hz, so the detail limit is 500 Hz

  true Hz  apparent Hz  honest?
     50.0         50.0      yes
    200.0        200.0      yes
    400.0        400.0      yes
    499.0        499.0      yes
    501.0        499.0 NO, impostor
    600.0        400.0 NO, impostor
    750.0        250.0 NO, impostor
    900.0        100.0 NO, impostor
    950.0         50.0 NO, impostor

Proof that the impostor is indistinguishable, sample for sample:
   true 900 Hz: +1.0000 +0.8090 +0.3090 -0.3090 -0.8090 -1.0000 ...
   true 100 Hz: +1.0000 +0.8090 +0.3090 -0.3090 -0.8090 -1.0000 ...
   largest difference: 3.33e-15
```

The last line is the one that matters. Fifteen decimal places of agreement is
not "close"; it is the same numbers. That is what makes impostor pitch
irrecoverable rather than merely annoying.

The script also confirms the 501 down to 499 case, which shows that the danger
starts immediately above the limit, not far above it.

---

Next: [M2. The complex exponential](M02-complex.md)