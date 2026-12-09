# M13. Impacts: how a stick meets a drum

## Names you will meet

- **Excitation**: whatever sets the model in motion.
- **Impulse**: a single sample of injected energy.
- **Nonlinear**: the output is not proportional to the input.
- **Contact force**: the force during the brief time the stick touches.
- **Explicit time stepping**: computing the future from the present, one step at
  a time.
- **Effective dynamic mass**: the mass the mallet behaves as, which is not the
  same as its static mass.

Plain words after this box: **strike**, **contact force**, **stick squish**.

---

## The idea

### Everything so far has been the drum. Now: the hit.

Every module up to here has described how the drum behaves *once moving*: its
patterns (M6), its damping (M7), its mesh (M10, M11). None of it says how the
motion starts.

That matters more than you might expect, because a drum's *character* is largely
in its attack. A soft mallet and a hard stick on the same drum produce very
different sounds. So the excitation model is not an afterthought.

### The simple one: an impulse

The simplest excitation injects a single value for one sample and then stops. He
calls it the  and notes it 
, meaning the stick does not notice what the drum is doing.

He is honest that this is unphysical: 

But it has a specific and important use, and his justification is worth reading
closely. An impulse contains **all frequencies in equal measure**. So hitting the
model with one impulse and then analysing the output reveals every pattern the
model can support, all at once. He puts it as: 

That is why every lab in this course uses an impulse. It is not realistic; it is
**diagnostic**. It is how you find out what the model is capable of, and it is
the standard first test of any audio system.

He also admits its downside honestly: on the membrane model, 
Because all frequencies start at once with equal energy, and a real strike does
not.

### The realistic one: a stick that squishes

A real mallet is a mass on a springy felt. When it touches the drumskin, the felt
compresses. The compression determines the force, and the force pushes the stick
back and the skin down.

3), after
Chaigne and Askenfelt. The force law is his equation 6.2.1:

$$F(t) = K\left[(\delta - u(t) + W(t))^+\right]^{\alpha}$$

Read each piece:

- $\delta$ is where the stick's centre of gravity started, measured from the
  untouched skin.
- $u(t)$ is where the centre of gravity is now. So $\delta - u(t)$ is how far the
  stick has descended.
- $W(t)$ is how far the skin has given way beneath it.
- Their combination is **the compression of the felt**: how much the stick has
  descended minus how much the skin retreated. If the skin retreated as much as the
  stick descended, the felt is not compressed and the force is zero.
- The $+$ superscript means , so if the felt is not
  compressed, the force is zero, not negative. Felt cannot pull.
- $K$ is how stiff the felt is.
- $\alpha$ is the **nonlinear** exponent, and it is the interesting part.

### Why the exponent matters

If $\alpha = 1$, force is proportional to compression: an ordinary spring. Felt
is not like that. Squeeze it a little and it gives easily; squeeze it a lot and it
stiffens sharply. That is a nonlinear response, and $\alpha$ captures it.

Chaigne and Askenfelt measured force-versus-compression curves for piano hammers,
through measurement of force-deformation curves, following the same method as used
for piano hammers.

is not equal to the static mass

And in  he identifies this as a source of error. Comparing with a finite
element model, he finds 
 He
explains that the finite element version weighted the displacements toward the
middle , and his average does not.

**This is a model of intellectual honesty worth studying.** He could have left the
comparison out, or blamed something else. Instead he names the approximation, names
the consequence, and explains the mechanism. That is how you build trust in a
model: not by claiming accuracy, but by knowing precisely where it fails.

### What the impact model buys you

Three things you cannot get from an impulse:

**Velocity-dependent brightness.** Hit harder and the felt compresses more, which
changes the force's shape, which changes the spectrum. So the model naturally
produces , the standard behaviour of real percussion.

**Contact time.** The stick stays in contact for a finite time (a few
milliseconds), which low-passes the excitation. This is why a soft mallet is dull.

 A drum roll is just
repeated contact events, and it only sounds right if each contact is modelled rather
than assumed.

### The honest limitations

Three, so you know what the model does not do.

**Single contact patch.** Real sticks have a distributed contact, and the skin's
shape under them matters (see above).

allows the force to go to zero (the positive-part rule) so the stick leaves, but
the subsequent free flight and re-strike are not modelled in detail.

**The felt's own dynamics are ignored.** Felt is a porous, dissipative material; the
is  rather than to be accurate
to a measurement.

That last phrase is the right standard for physical modelling, and it is worth
adopting as your own: **the goal is a convincing impression, not a numerical
match.** A model that sounds right for the right reasons and fails in understood
ways is a good model.

---

## Questions and answers

**Q1.** Why is an impulse useful even though it is impossible in reality?

$\;$

**A1.** Because it contains all frequencies equally, so one impulse reveals every
pattern the model can support. It is a diagnostic, not an imitation. Analysing the
impulse response is how you find out what the model is capable of before you try to
make it sound realistic.

$\;$

**Q2.** In the force law, why is the positive-part symbol needed?

$\;$

**A2.** Because felt cannot pull. If the computed compression is negative (the
stick has not yet touched, or has already left), the force must be zero. Without
the positive part, the formula would produce a spurious pull that would yank the
skin upward, which is unphysical and would inject energy.

$\;$

**Q3.** Two mallets: one with large $K$, one with small $K$. Which sounds brighter,
and why?

$\;$

**A3.** Large $K$ means a stiffer felt, so a shorter contact time and a sharper force
pulse. A short pulse contains more high frequencies, so it sounds brighter and
clickier. Small $K$ gives a longer, gentler contact, more low-frequency energy, and a
duller thump. This is a jazz drummer's brush versus a rock drummer's stick, and it
falls out of the model without any special handling.

$\;$

**Q4.** Why is the effective dynamic mass not the same as the stick's weight?

$\;$

**A4.** Because the percussionist is not letting the stick fall freely; the hand
drives it, and the hand's grip and motion change how the stick behaves during
contact. The effective mass is whatever mass reproduces the observed interaction, and
it must be found by measurement. It is a fitting parameter that happens to have a
physical interpretation.

$\;$

**Q5.** What happens if you set $\alpha = 1$ instead of the measured value?

$\;$

**A5.** The force becomes proportional to compression, an ordinary linear spring.
The attack becomes too soft and too predictable: the characteristic abrupt stiffening
of felt is lost, so the model responds too gently to a hard hit. The results will
sound  for a reason that is hard to diagnose by ear, which is why the
measurement matters.

$\;$

$\;$

**A6.** Because each node has a finite mass and the total force must be shared, or
the nodes would accelerate far too much. Dividing by the count means each node gets
its fair share, so the total impulsive effect is right regardless of how finely the
contact area happens to be meshed.

$\;$

**Q7. Explain
the mechanism.

$\;$

**A7.** The mallet presses hardest at the centre of contact and less at the edges,
because the mallet's face is curved. Averaging treats all covered nodes equally, so
it under-weights the centre, where the skin actually deflects most. The computed
compression is therefore too large (the model thinks the skin retreated less than it
did), which makes the force wrong across the contact. The result is mistimed, mis-sized

$\;$

**Q8.** Why does a drum roll sound different from repeated single strikes in a
naive model?

$\;$

**A8.** Because in a real roll the strikes interact with the still-ringing drum: the
skin is already moving when the next strike arrives, so the compression, and
therefore the force, differs from a strike on a resting skin. A model that resets the
naturally gets it right because the force depends on the skin's current displacement.

$\;$

instrumentaccurate to a measurement

```powershell
.\.venv\Scripts\python.exe -c "K=2.0e8; al=2.5; [print(f'compression {d*1000:.1f} mm -> force {K*d**al:8.1f} N') for d in (0.0002,0.0005,0.001,0.002)]"
```

```
compression 0.2 mm -> force      0.1 N
compression 0.5 mm -> force      1.1 N
compression 1.0 mm -> force      6.3 N
compression 2.0 mm -> force     35.8 N
```

```powershell
.\.venv\Scripts\python.exe -c "K=2e8; al=2.5; f=lambda c: K*max(c,0.0)**al; print([round(f(c),4) for c in (-0.001,0.0,0.001)])"
```

```powershell
.\.venv\Scripts\python.exe -c "
import numpy as np
N=8192; t=np.arange(N); fs=22050.0
def brightness(width):
    p=np.where(t<width, np.sin(np.pi*t/width), 0.0)
    S=np.abs(np.fft.rfft(p))**2
    f=np.fft.rfftfreq(N, d=1.0/fs)
    return float(S[f>2000.0].sum/S[f<=2000.0].sum)
[print(f'contact {w:4d} samples ({w/fs*1000:.2f} ms) -> high/low {brightness(w):7.4f}') for w in (20,40,100,400)]
"
```

```
contact   20 samples (0.91 ms) -> high/low  0.0044
contact   40 samples (1.81 ms) -> high/low  0.0004
contact  100 samples (4.54 ms) -> high/low  0.0000
contact  400 samples (18.14 ms) -> high/low  0.0000
```

a hard stick sounds brighter
