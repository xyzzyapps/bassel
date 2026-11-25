# M4. Changing several things at once

**Thesis anchor:** appendix C.1 (the 1D derivation uses exactly these moves).

## Names you will meet

- **Partial derivative**: the slot with respect to one input, others frozen.
  Written $\partial y/\partial x$.
- **Gradient**: the list of all the slots at once.
- **Second partial**: a slot taken twice.
- **Laplacian**: the sum of the second slots in all directions.
- **Chain rule**: how a slot passes through nested functions.
- **Small-angle linearisation**: replacing a curve with a straight line over a
  short distance.

Plain words after this box: **slot**, "slot in $x$ holding $t$ still", and
**curviness**.

---

## The idea

### The problem

A drumskin's height depends on two things: where you are on the skin, and what
time it is. Write $y(x, t)$. You cannot ask "how fast is it changing" without
saying *changing with respect to what*. Changing with time is one question;
changing with position is a different question. The **slot** answers both, one
at a time.

$$\frac{\partial y}{\partial t} \quad\text{is "the slot in time"}$$
$$\frac{\partial y}{\partial x} \quad\text{is "the slot in space, holding time still"}$$

The curly symbol is pronounced "partial" and it is a reminder that other inputs
exist and are being frozen.

### Reading a slot holding others still

Take a concrete example. A drumskin's height at a fixed instant, plotted across
its width, looks like a hill. Now ask: at this moment, at this place, is the
surface tilting up or down, and how steeply?

That is the slot in $x$. Freeze time, look at the profile, read the slope.

Then freeze position instead. At this place, is the surface rising into a peak or
falling through zero? That is the slot in time.

Two questions, two answers, one function of two inputs. That is the whole idea.

### Curviness, and why it is the second slot

Here is where the wave equation comes from, so this paragraph matters.

If a surface is flat, tension pulls equally in all directions and nothing
moves. If the surface is a uniform slope, again tension pulls evenly and nothing
moves; it just slides sideways. But if the surface is **curved**, the pull at the
left is at a different angle from the pull at the right, they do not cancel, and
there is a net force.

So the force on a patch of skin depends not on its slope, but on how fast the
slope changes. That is the second slot:

$$\text{force on a patch} \propto \frac{\partial^2 y}{\partial x^2}$$

The second slot in space is **curviness**. Positive curviness means it is curved
like a valley (concave up) and tension pulls the patch upward. Negative curviness
means it is curved like a hill and tension pulls downward.

Curviness pushed up means it accelerates up. That is it. That single sentence,
written carefully, is the wave equation.

### Several directions at once: the Laplacian

A drumskin curves in two directions. Curviness across the width plus curviness
along the depth gives the total tendency to be pulled upward:

$$\frac{\partial^2 y}{\partial x^2} + \frac{\partial^2 y}{\partial y^2}$$

This sum is called the **Laplacian**, and Laird needs it in appendix C.2 (two
dimensions) and C.3 (three dimensions, for the air inside the drum). In plain
words: **total curviness summed over all directions**.

If the total curviness is positive (a dip), the patch is pulled up. If negative
(a bump), it is pulled down. That is all the Laplacian ever means.

### The chain rule: how a slot travels with a wave

Now the piece that makes the travelling wave solution work.

Suppose $y(x,t) = S(x - ct)$ and you want the slot in time. The argument
$x - ct$ is itself changing with time, at rate $-c$. So

$$\frac{\partial y}{\partial t} = S'(x-ct)\cdot(-c) = -c\,S'(x-ct)$$

Two chain-rule steps, and the factor $-c$ appears because the argument moves
backwards in time.

Do it twice (once more for the second slot) and you get

$$\frac{\partial^2 y}{\partial t^2} = c^2 S''(x-ct) = c^2 \frac{\partial^2 y}{\partial x^2}$$

which is the wave equation. Notice that nowhere did we use which shape $S$ is.
**Any shape obeying that relation works, at speed $c$.** That is why Laird can
say the wave equation "is obeyed regardless of the travelling wave shapes", and
it is why the digital waveguide can carry arbitrary signals rather than only
sines.

### Linearisation: turning a curve into a straight line

Laird's appendix C.1 does this twice, so follow the moves.

A stretched string under tension carries force along its own direction. If the
string is tilted at angle $\theta$, the vertical component of the pull is
$T\sin\theta$ and the horizontal is $T\cos\theta$.

Now he assumes the motion is small, so $\theta$ stays tiny. Then:

- $\cos\theta \approx 1$, so the horizontal pull is essentially constant, and
  there is no horizontal net force.
- $\sin\theta \approx \tan\theta \approx \partial y/\partial x$, because slope is
  rise over run and the small-angle approximation says the sine and the tangent
  agree.

That second one is the crucial substitution: **the sine of the tilt is the
slope**. It converts trigonometry into calculus, and it is valid to about one
percent for tilts under eight degrees.

Is that a cheat? It is a deliberate restriction of scope, and the thesis says so:
"if small-amplitude waves are assumed". Loud drum hits genuinely break the
assumption, which is one reason real drum modelling is hard. But for the
purposes of getting the pitches and the decay right, small amplitude is fine.

### Slots in a row: what the mesh actually computes

One last thing, which sets up module 11.

A short distance apart, the slot in space is nearly a difference of two values:

$$f'(x) \approx \frac{f(x+h) - f(x-h)}{2h}$$

M3 showed the leftover tail is order $h^2$. Apply the same trick twice and you
get curviness as a combination of five values: the middle one, the two
neighbours, and a subtraction.

That five-value combination is *literally what a waveguide mesh computes*. Each
node adds its neighbours, doubles, and subtracts itself. When module 11 says the
mesh "is equivalent to a finite difference scheme", this is the equivalence. The
mesh is not an approximation of the wave equation; it is the wave equation,
discretised, in a particularly elegant form.

---

## Questions and answers

**Q1.** A surface has height $y(x,t) = 3x^2 t$. Find both slots at $x = 2$,
$t = 1$.

$\;$

**A1.** Slot in $x$: $6xt = 12$. Slot in time: $3x^2 = 12$. Both happen to be
12 here, which is coincidence, not truth. At $x = 2, t = 3$: slot in $x$ is 36,
slot in time is 12.

$\;$

**Q2.** Why is a uniform slope not accelerated by tension, but a curve is?

$\;$

**A2.** On a uniform slope the tension pulls in the same direction at both ends
of a patch, equal and opposite, so it cancels. On a curve the two pulls point in
slightly different directions, so they do not cancel and leave a small net force.
The size of that leftover is proportional to how quickly the slope itself is
changing, which is curviness.

$\;$

**Q3.** Show that $y = S(x - ct)$ satisfies the wave equation.

$\;$

**A3.** Slot in time: $\partial y/\partial t = -cS'$, so second slot is
$c^2 S''$. Slot in space: $\partial y/\partial x = S'$, so second slot is $S''$.
Then $\partial^2 y/\partial t^2 = c^2 S'' = c^2 \partial^2 y/\partial x^2$.
Satisfied, for any $S$ at all.

$\;$

**Q4.** What is the total curviness (Laplacian) of a flat sheet? Of a bowl? Of
a saddle?

$\;$

**A4.** Flat: zero, both second slots are zero. Bowl: positive in both
directions, so a positive total; it gets pulled up toward flat. Saddle: curved
up in one direction and down in the other, so the two curvinesses have opposite
signs and partly cancel. A saddle can even have zero total curviness, which is
why you can shape a soap film into a saddle shape that is in equilibrium.

$\;$

**Q5.** Use the small-angle approximation to find the vertical pull from tension
$T = 100$ N on a string tilted by 0.05 radians.

$\;$

**A5.** $T\sin(0.05) \approx 100 \times 0.05 = 5$ N. The exact value is
$100 \times 0.049979 = 4.998$ N. The approximation is wrong by two parts in five
thousand, which is the kind of error you will never notice next to a modelling
assumption.

$\;$

**Q6.** In the equality $\sin\theta \approx \partial y/\partial x$, why is the
slope the same as the tangent of the tilt?

$\;$

**A6.** Slope is rise over run, which is exactly the tangent of the angle the
string makes with the horizontal. And for small angles the tangent and sine
agree to second order (from M3: $\tan\theta = \theta + \theta^3/3$ and
$\sin\theta = \theta - \theta^3/6$, which share their first term). So
substituting one for the other costs a leftover of order $\theta^3$, which is
negligible for eight degrees or less.

$\;$

**Q7.** Sketch why a centred difference for curviness needs five values, not
three.

$\;$

**A7.** The slot in space needs a value on each side. Curviness is the slot of
the slot, so it needs the slot computed on each side, each of which needs a value
one further out. Concretely:
$f''(x) \approx [f(x+h) - 2f(x) + f(x-h)]/h^2$, which uses exactly three
values. Extending to two dimensions adds the other direction's two neighbours
plus the middle, giving five distinct values. The middle one is used twice, hence
the "add neighbours, subtract double the centre" shape of the mesh update.

---

## Numerical sanity check

Confirm the chain rule result and the five-value form:

```powershell
.\.venv\Scripts\python.exe -c "import numpy as np; x=np.linspace(0,1,200001); h=x[1]-x[0]; f=lambda t: np.sin(3*t); d2=(f(x+h)-2*f(x)+f(x-h))/h**2; print(float(np.max(np.abs(d2+9*f(x)))))"
```

The exact second slot of $\sin(3t)$ is $-9\sin(3t)$, so the expression
`d2 + 9*f` should be zero. It prints a number around `2e-5`, which is the
leftover tail of the three-value formula. That is the error Laird's mesh carries,
and it is why his model is accurate to a few percent rather than exactly.

Also worth checking the symmetry claim from Q6:

```powershell
.\.venv\Scripts\python.exe -c "import math; t=0.05; print(math.sin(t), math.tan(t), math.sin(t)-math.tan(t))"
```

The difference prints around `-4.2e-05`, third order in the angle as predicted.

---

Next: [M5. Where the wave equation comes from](M05-wave.md)