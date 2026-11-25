# Glossary and plain-word conventions

This is the course's dictionary. Read it once at the start, then use it as a
reference whenever a module says "see the glossary".

The rule for the whole course: **the formal name appears once, in a module's
"Names you will meet" box, and never again in the body text.** After that box
the plain word is used exclusively. This is not dumbing down; it is removing a
layer of translation that makes mathematics feel harder than it is.

---

## The substitutions

### Area, not integral

An **integral** is the total you get by adding up infinitely many infinitely
thin slices. The plain word is **area**, because that is literally what it is:
the area under a curve. If a formula has an integral sign in it, read "the total
piled up" or "the area".

- Formal: $\int_0^T f(t)\,dt$
- Spoken: "the area under $f$ from time zero to time $T$"

### Slot, not derivative

A **derivative** is how fast one thing changes when another changes. The plain
word used here is **slot**, short for the narrow interval you look through to
see the change.

- Formal: $\frac{dy}{dt}$
- Spoken: "the slot of $y$ with respect to time", or more loosely "how fast $y$
  is changing"

If the slope idea reads more naturally in a sentence, "slope" is used instead.
Both words mean the same object.

### Slot holding the others still, not partial derivative

When a thing depends on several inputs, a **partial derivative** is the slot
with respect to one input while the others are frozen. Plain: "how fast it
changes if only this one input moves".

- Formal: $\frac{\partial y}{\partial x}$
- Spoken: "the slot in $x$, holding $t$ still"

### Pattern, not eigenmode or normal mode

An **eigenmode** is a shape a vibrating thing can hold while all its parts move
at one frequency. Plain: **pattern**. A drum has patterns; a string has
patterns; a room has patterns. When a module says "the drum's patterns", it means
its eigenmodes.

- Formal: eigenmode, normal mode, mode shape
- Spoken: "pattern"

The number attached to a pattern is its **pitch** (formal: eigenfrequency,
resonant frequency).

### Still line, still ring, not nodal line

A **nodal line** is a place on a vibrating surface that does not move at all.
Plain: **still line**. On a circular membrane a still line can be a diameter
(still line) or a circle (still ring). These are the places where you can touch
a drum and hear almost no change, because that part is not moving anyway.

### Ingredient list, not spectrum

A **spectrum** is the list of how much of each frequency is present in a sound.
Plain: **ingredient list**. A pure tone has one ingredient. A cymbal has
thousands.

The tool that produces it is the **recipe finder** (formal: Fourier transform).
The discrete version, computed on a finite list of samples, is still called the
ingredient list in this course.

### Spread and add, not convolution

**Convolution** is what happens when every input sample is replaced by a copy of
a shape, and all the copies are added together. Plain: **spread and add**. Hit a
bell and you hear the strike smeared across time by the bell's response; that
smearing is spread-and-add.

- Formal: convolution, $y = x * h$
- Spoken: "spread each sample by the response and add"

### Stubbornness, not impedance

**Impedance** measures how much push is needed to produce a given motion. Plain:
**stubbornness**. A tight drumskin is stubborn: it takes a hard hit to move it
fast. Matching stubbornness between two joined materials is what stops a wave
bouncing back at the join.

- Formal: impedance, $R$ or $Z$
- Spoken: "stubbornness"

### Pitch-dependent speed, not dispersion

**Dispersion** means waves of different frequency travel at different speeds.
Plain: **pitch-dependent speed**. In a real stiff string the high notes run
slightly faster than the low ones, which is why a piano's upper octaves are
stretched. In a grid model the high notes usually run slightly *slower*, which
is the model's error.

### Behaviour card, not transfer function

A **transfer function** is a compact description of what a system does to each
frequency: how much it amplifies and how much it delays. Plain: **behaviour
card**. Show it a frequency, it tells you the gain and the delay.

- Formal: transfer function, $H(z)$ or $H(e^{j\omega})$
- Spoken: "its behaviour card"

### Treble drain, not low-pass filter

A **low-pass filter** lets low frequencies through and removes high ones. Plain:
**treble drain**. This course uses "treble drain" for the filter that models
viscous loss, because that is exactly its job: drain the treble faster than the
bass, as a real material does.

### Phase-only gate, not all-pass filter

An **all-pass filter** changes delay without changing loudness. Plain:
**phase-only gate**. It lets every frequency through at full strength but holds
some of them back in time. That is how a delay shorter than one sample is built.

### Filling in between, not interpolation

**Interpolation** is estimating values between measured points. Plain: **filling
in between**. When a waveguide must be a length that is not a whole number of
samples, filling in between is how the missing part is represented.

### Detail limit, not Nyquist frequency

The **Nyquist frequency** is half the sample rate. Above it, a sound cannot be
represented and turns into an impostor. Plain: **detail limit**: the finest
detail a given sample rate can carry.

### Impostor pitch, not aliasing

**Aliasing** is when a frequency above the detail limit masquerades as a lower
one. Plain: **impostor pitch**. The samples are genuinely identical, so no later
processing can unmask it.

### Taper, not window function

A **window function** is a smooth fade applied to the ends of a block of samples
before analysis, so the block does not appear to start and stop abruptly. Plain:
**taper**. A Hanning taper is a smooth hump that reaches zero at both ends.

### Runaway point, not pole

A **pole** is a value that makes a system's response blow up. Plain: **runaway
point**. Keeping every runaway point inside a certain circle is what makes a
filter safe to run.

### Delay bookkeeping, not z-transform

The **z-transform** is a way of writing a sequence so that "delay by one sample"
becomes "multiply by $z^{-1}$". Plain: **delay bookkeeping**. It turns a
difference equation into ordinary algebra.

### Leftover tail, not truncation error

**Truncation error** is the part of an exact answer that a finite approximation
throws away. Plain: **leftover tail**. When you keep the first three terms of a
series, the leftover tail is what you did not keep.

### Trial guess, not ansatz

An **ansatz** is a guessed form of solution, chosen because it usually works.
Plain: **trial guess**. Guessing that a vibrating thing moves sinusoidally is a
trial guess.

### Drum-rim waviness, not Bessel function

A **Bessel function** is the shape a circular membrane takes as you move outward
from the centre to the rim. Plain: **drum-rim waviness**. It is a wobble that
starts at one at the centre and crosses zero as you move out, and the places
where it crosses zero are the still rings.

### Factorial, smoothed, not Gamma function

The **Gamma function** extends the factorial to non-whole numbers. Plain:
**factorial, smoothed**. It appears only because the drum-rim waviness formula
needs it; nothing in the course depends on its deeper properties.

---

## Vocabulary you will still need in its formal form

Some words are clear enough that replacing them would cost more than it saves.
These are used as-is:

- **sample**: one measurement of a signal.
- **sample rate**: samples per second.
- **frequency**: cycles per second, in hertz.
- **amplitude**: how big the swing is.
- **phase**: where in the cycle you are.
- **decibel**: a way of writing ratios on a compressed scale.
- **mesh**: a grid of connected points.
- **node**: one point in a mesh, or one place in a pattern.
- **junction**: a point where several connections meet.
- **waveguide**: a path along which a wave travels.
- **rimguide**: a special short path at the edge of a mesh that reflects a wave
  back, so a curved boundary can be modelled.
- **membrane**: a stretched sheet, such as a drumskin.

---

## Units used throughout

| Quantity | Unit | Note |
|---|---|---|
| time | s | |
| sample rate | Hz | samples per second |
| frequency | Hz | cycles per second |
| wave speed | m/s | in physical units, or steps per step inside a model |
| tension | N/m | force per unit length across a cut |
| areal density | kg/m² | mass per unit area of a sheet |
| volume density | kg/m³ | mass per unit volume |
| impedance | N·s/m | stubbornness, force per unit velocity |
| decay | dB/s | how fast level falls |

Inside a mesh, distance is measured in **steps** and time in **samples**, so
speed is in "steps per sample", a pure number. The course switches between
physical units and pure numbers freely, and says which it is using.