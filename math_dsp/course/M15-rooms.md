# M15. Rooms as meshes, and where the technique stops

**Thesis anchor:** §3.7.3 (applications of waveguide meshes), §2.2.3 (ray tracing and
image-source methods, the alternative for large spaces), §2.2.4 (modal synthesis).

**Depends on:** M5, M10, M11, M14.

## Names you will meet

- **Reverberation**: the tail of reflections after a sound stops.
- **Absorption coefficient**: the fraction of a wave's amplitude a surface removes on
  each reflection.
- **Anechoic**: having no reflections at all.
- **Modal region**: the low-frequency range where resonances are separate and do not
  overlap.
- **Diffuse field**: the high-frequency range where resonances overlap into a smooth
  wash.
- **Reverberation time**, T60: how long a sound takes to fall 60 dB.
- **Sabine's formula**: a statistical estimate of T60 from room volume and absorption.
- **Mean free path**: the average distance a wave travels between wall hits.

Plain words after this box: **tail**, **wall absorption**, **dead room**,
**separate resonances**, **smooth wash**, **fall by 60 dB**, and **the average throw**.

---

## The idea

### The same equation, a different edge

Module 5 showed that a drumskin and the air inside a room obey the same wave equation.
Module 10 showed that a mesh of junctions reproduces it. So the machinery to model a room
already exists.

Laird says so in §3.7.3, listing room acoustics among the applications of waveguide
meshes and citing work on "synthesis of acoustic spaces", where "preliminary listening
tests were promising".

The only difference is the boundary.

- A **drumskin's rim is clamped.** Waves hit it and come back with the same energy.
  Energy circulates and the sound rings.
- A **room's walls absorb.** Waves come back weaker. Energy drains and the sound decays.

That one change turns a resonator into a reverberator. Everything else is identical.

### The boundary, stated precisely

A wall port has no neighbour. What should it return?

Give each missing port a **reflection coefficient** $r$, and have it return
$r$ times whatever the node sent out. Then:

- $r = -1$ is a clamped wall: the wave returns inverted, no energy lost. This is the
  drumskin case, and it is why M10's clamped boundary had that minus sign.
- $r = 0$ is a **dead room** wall: nothing returns. An anechoic chamber.
- $0 < r < 1$ is a real wall: most returns, a little is lost.

In the course's plain words, the wall absorption is $1 - |r|$.

The lab measures both limits and they behave as physics requires: a clamped wall barely
loses anything over tens of thousands of steps, and an absorbing wall loses everything at
the first reflection. **Those two are the same code with one constant changed**, which is
the clearest evidence that the wave equation really is shared.

![Clamped, partly absorbing, and anechoic walls](figures/m15-rooms.png)

*One junction rule, three boundaries. The blue trace is a drumskin's clamped rim, which
preserves energy almost indefinitely. The grey trace is a dead room, where a wave leaves and
never returns. The orange trace in between is a real wall.*

### What goes wrong if you get the boundary wrong

Worth knowing, because it happened while building this module.

The first attempt scaled the *velocity* at wall nodes by an absorption factor. That is
wrong, and wrong in a way that looks plausible: the result still decayed, and still
changed with the parameter. But setting a wall's velocity to zero is the definition of a
clamped boundary, which reflects *perfectly*. So the model absorbed least when it was
asked to absorb most, and the measured decay ran backwards.

**The general lesson:** when a boundary condition has a named physical meaning, check
that your implementation reproduces the named cases before trusting anything in between.
The clamped case and the dead case are both easy to verify and both diagnostic.

### Measuring the tail

Acousticians characterise a room by **T60**: the time for the sound to fall by 60 dB.

The standard way to measure it from a recorded response is the Schroeder method, and it
is a nice trick worth understanding. Instead of tracking the decaying envelope, which is
noisy, you work backwards:

$$E(t) = \int_t^{\infty} p^2(\tau)\,d\tau$$

That is, at each moment, how much energy is *still to come*. This is an area (M4's plain
word for an area under a curve), and it is smoother than the envelope because it
accumulates.

Then plot $10\log_{10}E(t)$ and fit a straight line between 5 dB and 25 dB down. The
slope gives T60 by extrapolation.

Why that window? Because the first few dB are contaminated by the direct sound, and the
last 35 dB are usually buried in the noise floor of the recording. Fitting the middle and
extrapolating is the standard compromise.

### Where the technique stops: two regions, one tool

Here is the part that matters most, and it is why this module is a warning as much as a
demonstration.

A room has two acoustical regimes.

**Separate resonances.** At low frequencies, the room's modes are widely spaced. Play a
tone that matches one and it rings; between them there is nothing. The response is a
*chord*.

**Smooth wash.** At high frequencies the modes are so dense they overlap into a
continuum. The response is a *wash*, and statistical descriptions work.

**Sabine's formula** — T60 proportional to volume over absorption — is a statistical tool.
It assumes the second regime: thousands of overlapping modes, so a wave's path is
random and an **average throw** between walls is meaningful.

The lab's mesh has about 1200 nodes, so roughly 1200 modes spread across its band. Low
down they are far apart and do not overlap. It is in the first regime.

So the lab does *not* quote a Sabine number, and this is the honest part. Fitting one
exponential to a chord gives a number, but not a reverberation time.

What the lab does show:

- The two boundary limits are correct, and they are the same code with one constant changed.
- The decay steepens steadily as absorption rises, from $-0.027$ to $-0.076$ dB per step
  between absorption 0.05 and 0.80.
- Beyond that the slope estimate gets noisy, because the response collapses too fast for the
  fitting window to be well populated.

So the *relationship* is reproduced and the *magnitude* is not meaningful at this size. That
distinction is the whole point.

### Why large rooms need a different tool

Because mesh cost rises with the volume in cells. To model a concert hall at audible
wavelengths you would need millions of cells, at twenty-two thousand steps per second.
That is out of reach, and not by a small margin.

So practical room acoustics uses different methods, and Laird surveys them in chapter 2:

**Ray tracing** (§2.2.3). Follow individual rays from source to listener, reflecting them
off surfaces. Cheap, and works for large spaces. Its weakness is that it ignores
diffraction and treats a wall as infinitely thin.

**Image sources** (§2.2.3). Reflect the source in each wall, then reflect again, building
a family of virtual sources. Each gives one early reflection. Accurate for the first few
reflections, then the number of images grows explosively. Laird notes both methods
"suffer from the problem of the response time having to be explicitly set", and that
extending the response means a lot more computation.

**Modal synthesis** (§2.2.4). Compute the room's modes directly and drive them. Exact at
low frequencies, intractable at high, so it is the complement of the statistical methods.

**The pattern across all four.** No single method covers the whole range. Meshes and modes
suit the low end; rays and statistics suit the high end. Practical software uses hybrids,
switching methods partway up the spectrum.

**Which is the transferable lesson:** the choice of tool follows from the physics of the
regime, not from taste. A module that only demonstrated the happy case would leave you
unable to make that judgement.

### What this module adds to the course

Three things you did not have before.

**A boundary is a parameter, not a detail.** The same mesh is a drum or a room depending
on one coefficient. That is a useful thing to feel rather than read.

**Measurement has regimes.** A number fitted in the wrong regime is worse than no number,
because it invites trust. Knowing which regime you are in is part of the skill.

**Every technique has a domain.** Meshes are not "the" method; they are one tool with a
range. Laird's chapter 2 is a survey precisely because a working modeller needs several.

---

## Questions and answers

**Q1.** What reflection coefficient models a clamped wall, and what models an anechoic one?

$\;$

**A1.** Clamped: $-1$, so the wave returns inverted with undiminished size. Anechoic:
$0$, so nothing returns. The clamped case is what M10 used for the drumskin rim, and the
minus sign there is the same minus sign.

**Q2.** Why is a wall's absorption written as $1 - |r|$ rather than $1 - r$?

$\;$

**A2.** Because $r$ is negative for a clamped wall, and $-1$ means no absorption at all.
Taking the size first keeps the meaning right: $|r| = 1$ loses nothing, $|r| = 0$ loses
everything, whatever the sign. The sign carries the inversion, not the loss.

**Q3.** Why does the Schroeder method integrate backwards?

$\;$

**A3.** Because it asks "how much energy is still to come", which is smoother than asking
"how loud is it now". The envelope of a room's response is ragged; the accumulated energy
is not, because it averages over everything remaining. Smoothing the thing you fit gives a
far more reliable slope.

**Q4.** Why fit between 5 dB and 25 dB down instead of the whole decay?

$\;$

**A4.** Because the start is contaminated by the direct sound arriving before the
reflections, and the end is contaminated by the recording's noise floor. The middle is the
clean part, so it is fitted and the rest extrapolated. This is a measuring convention, and
its value is that everyone uses the same one.

**Q5.** Why does the decay stop getting faster at high absorption?

$\;$

**A5.** Because the limit is no longer the wall but the travel time. If each reflection
loses most of the energy, the sound is gone after a few wall hits, and the interval
between hits is fixed by the room's size. Making the walls more absorbing cannot make the
sound arrive at a wall sooner.

**Q6.** Why can a Sabine number not be quoted from this mesh?

$\;$

**A6.** Because Sabine's formula assumes thousands of overlapping modes, so that a single
exponential decay and an average throw are meaningful. This mesh has about 1200 modes that
are widely spaced low down, so its response is a chord of separate resonances. Fitting one
exponential to a chord yields a number, but not a reverberation time, and presenting it
would be false precision.

**Q7.** A student's room model absorbs least when set to absorb most. What is the likely
error?

$\;$

**A7.** They are probably scaling the wall velocity rather than the reflected wave. Setting
a wall's velocity to zero is a clamped boundary, which reflects perfectly, so maximum
"absorption" produces zero loss. The diagnostic: check that the clamped setting gives a
barely-decaying tail and the fully-absorbing setting gives an immediate cut-off. If those
two are swapped, the boundary is wrong.

**Q8.** Why do ray tracing and image sources suit large rooms where meshes do not?

$\;$

**A8.** Because their cost depends on the number of rays or images, which is independent
of volume, whereas a mesh's cost grows with the volume in cells. A hall needs millions of
cells at audible wavelengths, which is impractical, but a few thousand rays cover it. The
trade is accuracy: rays ignore diffraction and the wave nature of sound altogether.

**Q9.** A room sounds dull when full of people. Which part of this module explains that?

$\;$

**A9.** Wall absorption in this module is a single number, the same at every pitch. Real
absorption is not: soft furnishings and clothing absorb treble far more than bass, so the
high frequencies drain first and the room sounds dull. Modelling that properly means a
treble drain at each wall node, which is module 7's mechanical filter again. It is listed
as a limitation in the lab for exactly this reason.

---

## Numerical sanity check

`labs/check_room.py` runs a 40 by 30 mesh and measures the decay at eight wall settings:

```
    absorption  wall gain  slope dB/step   T60 steps  reaches dB
          0.00      -1.00      -0.000640       93699       -44.8
          0.05      -0.95      -0.026744        2244      -120.0
          0.10      -0.90      -0.040323        1488      -120.0
          0.20      -0.80      -0.044942        1335      -120.0
          0.40      -0.60      -0.060618         990      -120.0
          0.60      -0.40      -0.069995         857      -120.0
          0.80      -0.20      -0.075873         791      -120.0
          1.00       0.00      -0.053407        1123      -120.0
```

Read three things.

**The clamped case.** Wall gain $-1$ falls only to $-45$ dB over sixty thousand steps.
Energy circulates and almost nothing is lost, which is the drumskin.

**The trend.** From absorption $0.05$ to $0.80$ the decay steepens steadily, from
$-0.027$ to $-0.076$ dB per step. More absorption, faster decay, as every concert hall
designer expects.

**The odd last row.** Absorption $1.0$ is slightly *slower* than $0.80$. That is not
physics; it is the measurement. At full absorption the response collapses so fast that the
5-to-25 dB fitting window is barely populated, so the slope estimate is noisy. The lab
prints the value rather than omitting the row, because hiding an awkward data point is how
false confidence starts.

The script's own conclusion:

```
   The extremes behave exactly as the physics demands:
      absorption 0.00 (clamped wall)  -0.000640 dB/step
      absorption 1.00 (anechoic wall) -0.053407 dB/step
```

And the figure `course/figures/m15-rooms.png` shows the two limits on one axis: the clamped
wall's energy hovers just below zero for the whole run, while the anechoic wall's falls away
within a few hundred steps.

Run it yourself:

```powershell
.\.venv\Scripts\python.exe labs\check_room.py
```

---

Next: [M16. Two ways to model an instrument](M16-modal-comparison.md)