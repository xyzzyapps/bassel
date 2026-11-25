# M14. Stiffness, and how a real material loses energy

**Thesis anchor:** §3.5 (internal viscous friction and stiffness), §8.1.1 and §8.1.2
(future work on both), appendix F.2 (the treble drain's response).

**Depends on:** M5, M6, M7, M11.

## Names you will meet

- **Stiffness**: a material's resistance to being bent, beyond the resistance it
  already has from tension.
- **Viscous friction**: internal rubbing that converts motion into heat.
- **Frequency-dependent loss**: attenuation that grows with pitch.
- **Dispersion**: wave speed that depends on pitch.
- **Loss law**: the rule saying how much each pitch is attenuated.

Plain words after this box: **stiffness**, **internal rubbing**, and
**pitch-dependent loss**. This module avoids the word "dispersion" in the body
because M11 already established the plain term for it.

---

## The idea

### Everything so far assumed a perfect material

Modules 5 to 11 modelled an ideal membrane: perfectly flexible, and losing energy
only where we deliberately put a filter. Real drumskin is neither.

Two departures matter, and Laird treats them separately.

### Departure one: stiff materials bend back

A rubber band and a steel rod are both elastic, but they feel different because the
rod resists bending as well as stretching. That extra resistance is **stiffness**, and
it is a restoring force of a different kind.

How does stiffness change the wave equation? A stretched string's restoring force
comes from curviness (M4). A stiff rod's restoring force comes from *how fast the
curviness changes* — a fourth slot rather than a second. So the equation gains a
fourth-order term:

$$\frac{\partial^2 y}{\partial t^2}
= c^2\frac{\partial^2 y}{\partial x^2}
- \kappa^2 \frac{\partial^4 y}{\partial x^4}$$

where $\kappa$ measures stiffness. Laird does not solve this; he states the
consequence, which is all a modeller needs:

> "Stiffness causes the speed of wave travel to become frequency dependent, a
> phenomenon known as dispersion. Generally, high frequencies propagate faster than
> low frequencies."

That is the important sentence. **In a stiff material, high notes run faster than low
notes.** The result, audible on any piano, is that the upper octaves are stretched
slightly sharp. Piano tuners compensate by ear, and the stretch is called the Railsback
curve.

Contrast that with a grid model, from M11: there, the high notes run *slower* because
of the discretisation. So a mesh and a stiff string have opposite errors. That is a
useful thing to know when a model sounds wrong: if the high partials are flat, suspect
the grid; if they are sharp, suspect that nothing is modelling stiffness.

### Departure two: materials rub against themselves

Real materials lose energy internally as they deform. Fibres slide, polymers rearrange,
and the motion becomes heat. This is **internal rubbing**, and it is the dominant loss
in a drumskin — far larger than the loss of energy into the air.

Its signature is what makes it audible. Higher pitches deform the material faster, so
more rubbing happens per second, so **high pitches fade first**. Laird states it
directly:

> "When this occurs kinetic and potential energy are effectively lost as they are
> converted into heat. The higher frequencies lose energy at a greater rate than the
> lower frequencies."

That ordering is why a struck object sounds like a struck object. A model with equal
loss at every pitch sounds synthetic, and no amount of tuning fixes it, because the
timbre of the decay is the wrong shape.

### What Laird does about it, and what he admits

He does not model the mechanism. He models the *effect*:

> "It is possible to model the effect rather than the cause; the effect being that high
> frequencies suffer a greater loss than low frequencies. Naturally a lowpass filter can
> be used for this purpose."

So the treble drain of M7 does double duty: it is the damping knob of C2, and it is
also the internal-rubbing model. One first-order filter, one coefficient, and the whole
pitch-dependent loss law comes along.

He is explicit that this is a compromise, and lists the better version as future work
in §8.1.1: "Modelling Internal Viscous Friction". The honest position is that a
one-knob filter captures the *trend* and not the *law*.

### The surprising part: one knob gives the right shape

Here is something worth knowing, and the lab measures it.

A first-order treble drain's gain is

$$|H| = \frac{1+a}{\sqrt{1 + 2a\cos\omega + a^2}}$$

(Laird F.35, derived in M7). Expand the denominator for small frequencies. The cosine
is about $1 - \omega^2/2$, so the whole expression is very nearly

$$|H| \approx 1 - k\,\omega^2$$

for some constant $k$. **The attenuation grows with the square of frequency.**

That is exactly the classic law for internal rubbing in a solid. Laird never writes it
down, and does not need to: his one-knob filter produces the right *shape* for free,
because of how a first-order feedback loop responds near zero frequency.

The lab confirms this to the decimal: the treble drain's predicted decays are
$-16.4, -41.5, -74.4, -85.9, -114.7$ dB/s, and a literal square law gives
$-16.4, -41.5, -74.6, -86.2, -115.1$ dB/s. Agreement within half a percent.

**This is why his simple choice works.** It is not a lucky approximation. It is the
right law, reached by a cheaper route.

![Three loss laws on the same partials](figures/m14-loss-laws.png)

*The blue and red curves overlap almost exactly, which is the finding: a one-knob treble
drain and a literal square law give the same decay shape. The grey line is uniform loss,
which nothing physical does.*

### Where the simple model runs out

Two honest limits, both visible in the lab's numbers.

**Beyond the band, the shape is wrong.** The square law keeps growing without limit as
pitch rises. The real drain cannot: it must reach a floor, because a filter's gain
cannot fall below zero. So above a certain pitch the two diverge, and the drain
under-damps the very highest partials relative to the square law.

**It cannot produce the sharpness of a real stiff material.** Because the drain only
attenuates (Laird's §3.5 notes high frequencies lose energy faster), it cannot make
high notes travel faster. Stiffness and damping are different effects, and one filter
delivers only the second.

### What the missing stiffness costs

For a drum, not much, which is why Laird omits it. A mylar drumskin is thin and
lightly tensioned; its stiffness matters mainly at the very top of its range.

For a piano it matters enormously. Piano strings are thick steel at high tension, so
stiffness is large, and the stretched octaves are a defining feature of the instrument.
A physical model of a piano that omits stiffness sounds wrong in a way no damping
adjustment can fix.

The general lesson: **which physics you can omit depends on the instrument, not on the
mathematics.** Laird's justification for omitting stiffness is physical, and he says so
rather than claiming the term is negligible in general.

### What §8.1 asks for, and why it is hard

His future work lists both effects as open problems. Two reasons they are hard.

**Stiffness needs a fourth-order term.** A fourth slot needs more neighbouring points,
which means a bigger stencil, which means more computation and a different stability
condition. Laird notes this would complicate the pitch-dependent-speed analysis of M11
considerably.

**The loss law needs a better shape.** A filter that matches a measured loss curve
needs more than one knob, which costs arithmetic at every node. On a mesh with a
thousand nodes running at 22 kHz, that is a real constraint.

Both remain open in the general case, which is why the thesis lists them as future work
rather than solutions.

---

## Questions and answers

**Q1.** A piano's upper octaves sound sharp. Is that stiffness or a grid error?

$\;$

**A1.** Stiffness. Real steel strings make high notes travel faster, so the high
partials are sharp. A grid error goes the other way, making high partials flat. The
direction of the error tells you which effect you are hearing, and that diagnostic is
the most practical thing in this module.

**Q2.** Why does internal rubbing make high pitches fade first?

$\;$

**A2.** Because the material deforms faster at high pitch, so more rubbing happens per
cycle and per second. The energy lost per cycle is roughly proportional to how fast the
deformation changes, and the total loss per second therefore rises steeply with pitch.

**Q3.** Show that a first-order drain's attenuation grows as the square of frequency at
low frequency.

$\;$

**A3.** Start from $|H| = (1+a)/\sqrt{1+2a\cos\omega+a^2}$ with $a$ negative, so it is a
drain. Put $\cos\omega \approx 1 - \omega^2/2$. The denominator becomes
$\sqrt{(1+a)^2 - a\omega^2}$, which is $(1+a)\sqrt{1 - a\omega^2/(1+a)^2}$. For small
$\omega$ that is $(1+a)(1 - a\omega^2/(2(1+a)^2))$, so
$|H| \approx 1 - a\omega^2/(2(1+a))$. Since $a$ is negative, the coefficient is
positive, so attenuation grows with $\omega^2$. Confirmed.

**Q4.** Why can a treble drain not make high notes travel faster?

$\;$

**A4.** Because it only changes loudness, not timing, in the way stiffness does. A
filter's phase does change timing, but the drain's phase response cannot mimic a
fourth-order stiffness term: it has one knob and two states, while stiffness is spread
across the whole medium. Getting the speed effect needs the fourth-order term added to
the equation itself.

**Q5.** Laird's model under-damps the highest partials compared with a true square law.
Why does he get away with it?

$\;$

**A5.** Because the highest partials are already so heavily damped that they are gone
within a few tens of milliseconds, where the ear hears them as attack rather than as
tones. Being wrong about something inaudible is a defensible trade, and it is the kind
of judgement that distinguishes an engineer from a mathematician.

**Q6.** The lab reports exact agreement on isolated partials but poor agreement on a
mixed signal. Which result is trustworthy, and why?

$\;$

**A6.** The isolated one. On a mixed signal the detector cannot separate a fast partial
from its neighbours within a short analysis block, so it measures leakage rather than
the partial. That is a limit of the measurement, not of the loss law. Making the
distinction matters, because a naive reading would conclude the loss law was wrong when
the analysis was.

**Q7.** Why is omitting stiffness defensible for a drum but not for a piano?

$\;$

**A7.** Because the ratio of stiffness to tension differs by orders of magnitude. A thin
lightly-tensioned mylar skin is dominated by tension; a thick highly-tensioned steel
string is not. The mathematics is identical in both cases; only the size of the fourth
slot differs. Which is why the decision is physical, and why Laird justifies it that
way rather than claiming the term is generally negligible.

**Q8.** If stiffness makes high notes fast and the grid makes them slow, could you use
one to cancel the other?

$\;$

**A8.** In principle yes, and that is a real technique: tuning the grid's speed error
against a physical stiffness model. In practice it is delicate, because the two errors
have different shapes as functions of frequency even when they have opposite signs. It
usually improves a narrow band and makes things worse outside it. Worth knowing as an
option, not a solution.

---

## Numerical sanity check

`labs/check_loss_laws.py` compares uniform loss, the treble drain derived from Laird's
filter, and a literal square law:

```
Predicted decay of each partial, dB per second

    #         uniform    treble drain      square law
    1           -20.0           -16.4           -16.4
    2           -20.0           -41.5           -41.5
    3           -20.0           -74.4           -74.6
    4           -20.0           -85.9           -86.2
    5           -20.0          -114.7          -115.1
    6           -20.0          -138.6          -139.2
    7           -20.0          -162.0          -162.8
```

The treble drain and the square law agree to about half a percent across the whole
audible range. That is the module's central claim, measured rather than asserted.

```
Measured, one partial at a time
   treble drain
      partial 1: predicted    -16.4   measured    -16.4 dB/s
      partial 5: predicted   -114.7   measured   -114.7 dB/s
```

Exact agreement, so the detector is sound and the loss law is implemented correctly.

And the honest caveat:

```
   Measuring a fast partial inside a dense spectrum is limited by
   frequency resolution, not by the loss law.
```

Run it yourself:

```powershell
.\.venv\Scripts\python.exe labs\check_loss_laws.py
```

---

Next: [M15. Rooms as meshes](M15-rooms.md)