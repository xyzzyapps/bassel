# C4. Capstone: fixing the boundary

**Depends on:** M10, M11, M15.
**Script:** `labs/check_rimguides.py`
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

boundary shape as not all nodes will lie on this boundary, giving the model a jagged
edge.

```
   predicted fundamental   0.013532
   measured, wave          0.013636
   measured, recursion     0.013636
   disagreement            0.000 %
```

```
   clamped jagged edge: 0 stubs
     mean absolute error     3.11 %

   stubs to true circle: 134 stubs, mean length 1.27 samples
     mean absolute error     2.04 %
```

 — and treats his stubs as the best available approximation rather than an exact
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

**Q4.** Why does raising the mesh radius not reduce the error to zero?

$\;$

**A4.** Because it reduces the *jaggedness* but does not remove the *dispersion*. The
boundary becomes smoother as the radius grows, so the geometric error falls, but the
pitch-dependent wave speed of module 11 remains. A bigger mesh is more accurate but never
exact, because a grid is not a continuum.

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
 to  to , which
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

**Report the residual.** The honest headline is 
. A headline of  would have been false, and
would have hidden the fractional-delay work still to do.

---

Back to: [C3](C3-mesh-accuracy.md) · [course index](../index.md)