# C4. Capstone: fixing the boundary

**Depends on:** M10, M11, M15.
**Script:** `labs/check_rimguides.py`
**Thesis anchor:** §4.1.3, equations 4.1.7 to 4.1.9, and figure 4.4.

## What you are doing

Capstone C3 showed that a mesh reproduces a membrane's pitches to within a few percent.
This capstone asks what the remaining error is made of, and fixes the part that can be
fixed.

Plain words used here: **stub**, **jagged edge**, **bounded**, and **residual**.

It is the most demanding capstone in the course, because it is the one where you have to
be suspicious of your own code before you can trust a result.

---

## The problem

A triangular mesh cannot be a circle. Its boundary is a jagged polygon, and the effective
radius depends on which direction you measure. So every pitch is slightly wrong, and
wrong by a different amount depending on the pattern's orientation.

Laird's §4.1.3 states it plainly: clamping the edge nodes "will only approximate the
boundary shape as not all nodes will lie on this boundary, giving the model a jagged
edge."

His fix is the **rimguide**, and the idea is elegant:

> Instead of making the mesh fit the physical size, add a small piece of timing at the
> edge so that the total round trip is right, whatever the mesh's exact diameter turns
> out to be.

Each edge node's stub is sized so that the path from that node out to the true circle and
back is the right length. The stub's stubbornness is scaled to make up the ports the node
is missing, so it still looks like a six-port interior node to its neighbours.

---

## The trap you will fall into

This capstone is written from experience, because the first two attempts at this lab were
wrong, and the way they were wrong is instructive.

**Attempt one: add the stub to the velocity recursion.**

A first-order stub is a delayed, inverted feedback term:

$$v_j(t+1) = \frac{2}{6}\left[\sum v_i(t) - s\,v_j(t-L-1)\right] - v_j(t-1)$$

It looks harmless. It is unstable for any stub longer than one sample. The extra feedback
path breaks a stability limit, and the energy grows past $10^{250}$ within a few thousand
steps.

**The lesson:** a second-order recursion with a delayed term in it is not automatically
stable. If you add a feedback path, check that the system stays bounded before you measure
anything else.

**Attempt two: build the wave version and compare sample-for-sample with C3.**

Wave variables fixed the stability. But the two formulations start from different initial
states — the recursion starts from rest and is struck, the wave form starts from a static
displacement — so their transients can never match sample for sample, even though the
operators agree.

**The lesson:** when two formulations differ in state encoding, compare *observable
physics* (pitches), not samples. Measuring the wrong thing makes a correct implementation
look broken.

---

## What the lab does

Three checks, in the only order that makes sense.

**Step 1, self-check.** With no stubs, the wave formulation must find the same fundamental
as C3's recursion. If it does not, the wave bookkeeping is wrong and nothing later counts.

```
   predicted fundamental   0.013532
   measured, wave          0.013636
   measured, recursion     0.013636
   disagreement            0.000 %
```

**Step 2, boundedness.** A stub must not inject energy. The lab reports peak and final
values and confirms they are finite, because a mis-scaled stub grows without limit.

**Step 3, pitches.** Only now is the improvement measured.

```
   clamped jagged edge: 0 stubs
     mean absolute error     3.11 %

   stubs to true circle: 134 stubs, mean length 1.27 samples
     mean absolute error     2.04 %
```

---

## The result

**3.11 percent down to 2.04 percent.** A one-third reduction in pitch error, from adding a
one-sample stub to each edge node.

And the residual is not zero, for a reason worth understanding. A stub is a single fixed
length. A true circle needs a delay that varies with pitch, because the mesh's own wave
speed varies with pitch (module 11). Laird says as much — a truly circular boundary "is not
possible" — and treats his stubs as the best available approximation rather than an exact
fix.

So the honest summary is: **rimguides remove a third of the error, and the rest is a limit
of the method rather than a bug.**

---

## Do it yourself

**Q1.** Why must a stub's stubbornness be $(6-n)$ rather than some fixed value?

$\;$

**A1.** Because it has to make the node look like an interior node to its neighbours. An
interior node has six ports of stubbornness $R$, so its total is $6R$. An edge node with
$n$ real ports has $nR$, so it needs $(6-n)R$ more. Any other value leaves an impedance
mismatch, which reflects off a boundary that should not exist.

**Q2.** Why does the first attempt at this lab diverge, when a single isolated stub is
stable?

$\;$

**A2.** Because the stability depends on the whole coupled system, not on each part alone.
A delay line and a feedback term can each be stable in isolation and unstable together,
because the coupling adds phase at some frequencies that neither had alone. This is the
same phenomenon the CFL condition describes in module 11, in a different guise.

**Q3.** The stub length in the lab is 1.27 samples on average, but a length must be a whole
number of samples. How is a non-integer handled?

$\;$

**A3.** It is not, in this lab: the length is rounded to the nearest whole number. That is
a real limitation, and it is why the improvement is a third rather than nearly all. The fix
would be a fractional stub using the phase-only gate from module 9, which is exactly what
Laird does for the rimguide delays in §4.1.3.

**Q4.** Why does raising the mesh radius not reduce the error to zero?

$\;$

**A4.** Because it reduces the *jaggedness* but does not remove the *dispersion*. The
boundary becomes smoother as the radius grows, so the geometric error falls, but the
pitch-dependent wave speed of module 11 remains. A bigger mesh is more accurate but never
exact, because a grid is not a continuum.

**Q5.** If rimguides only fix a third of the error, why does Laird bother?

$\;$

**A5.** Because the error they fix is the *systematic* one. A jagged boundary biases every
pitch in a direction that depends on the pattern's orientation, which destroys the
*relationships* between the partials. Module 6 showed that those relationships are what make
a drum sound like a drum. Removing a bias matters more than its magnitude suggests, because
the ear is far more sensitive to wrong intervals than to uniform mistuning.

**Q6.** Your mesh's energy grows without limit after you add stubs. What do you check, in
what order?

$\;$

**A6.** First, set the stub length to zero and confirm the mesh is stable, which isolates
whether the stub is the cause. Second, set the stub length to one and confirm stability,
which tests whether the problem is length-dependent. Third, check the stubbornness scaling —
too much stubbornness in a feedback path is the commonest cause. That order goes from
"is it the stub at all" to "is it the stub's size" to "is it the stub's gain", which
localises the fault fastest.

---

## What this capstone teaches

Three transferable skills, and none of them is about drums.

**Build the self-check before the measurement.** Both failed attempts were caught by a
check written first. Without it, they would have produced plausible numbers and I would
have written them up as results.

**Compare observables, not internals.** Two implementations can be equivalent while
producing different sample streams. Checking pitches rather than samples turned a false
alarm into a diagnosis.

**Report the residual.** The honest headline is "a third of the error, the rest is
methodological". A headline of "rimguides fix the boundary" would have been false, and
would have hidden the fractional-delay work still to do.

---

Back to: [C3](C3-mesh-accuracy.md) · [course index](../index.md)