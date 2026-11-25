# M16. Two ways to model an instrument

**Thesis anchor:** §2.2.4 (modal synthesis), §2.2.5 (Modalys), and by contrast §2.2.8
(digital waveguide). Laird's choice of method is a judgement, and this module examines it.

**Depends on:** M6, M7, M10, M11, M14.

## Names you will meet

- **Modal synthesis**: building a sound as a sum of decaying sinusoids at known partial
  pitches.
- **Eigenvalue problem**: finding the patterns a shape naturally has.
- **Closed form**: an exact formula you can write down.
- **Emergent behaviour**: behaviour that comes out of a rule without being put in.

Plain words after this box: **sum of sinusoids**, **known pitches**, **exact formula**,
and **behaviour nobody programmed**.

---

## The idea

### Two completely different bets

There are two ways to make a drum sound with a computer, and they bet on opposite things.

**The modal bet.** Work out the drum's patterns and pitches on paper (module 6 does
exactly this), then synthesise the sound as a sum of decaying sinusoids at those pitches.
Four lines of code. Exact. Fast.

**The waveguide bet.** Do not work anything out on paper. Write down what one point does
when pushed by its neighbours (module 10), run it a million times, and let the patterns
appear.

Laird takes the second bet, and he has to justify it, which is what §2.2 is for. This
module takes the comparison seriously by building the same drum both ways.

### The modal method, in full

Here is the entire thing:

$$y(t) = \sum_k A_k\, e^{-t/\tau_k}\, \sin(2\pi f_k t + \phi_k)$$

Each $f_k$ is a pattern's pitch from module 6. Each $A_k$ is how hard the strike drove
that pattern. Each $\tau_k$ is how fast it fades.

That is not a simplification of the method. **That is the method.** It is a loop over a
handful of sinusoids.

### What each method needs to know

This is the crux, and it is where the two diverge.

**Modal synthesis needs the answers.** It needs $f_k$, $A_k$ and $\tau_k$ before it can
run. For a circular drumskin those come from module 6's drum-rim crossings, and a strike
amplitude comes from evaluating the pattern's shape at the strike point. All closed-form.

For a drumskin with a **bearing edge** — the angled rim that real drums have — there is no
closed form. The shape is no longer a circle, so the patterns are no longer drum-rim
crossings, and you would have to solve a pattern problem numerically before you could
start synthesising. Laird's §4.2 spends an entire section on the bearing edge precisely
because it is one of the things that makes a drum a drum.

**A waveguide mesh needs only a rule.** It needs to know what one point does, and nothing
else. Then the pitch of every pattern comes out of running it. Nobody has to know the
answer in advance.

That is the trade, stated plainly: **modal synthesis wants knowledge; a mesh wants
computation.**

### The cost, measured rather than asserted

The lab counts operations, crudely but honestly.

For six partials, modal synthesis needs about eighteen operations per sample: three per
sinusoid, for the envelope, the oscillation and the accumulate.

For a mesh at the same pitch, the lab needs 1733 nodes, and each node does about eight
operations per step to gather six neighbours, multiply, and filter. That is roughly
thirteen thousand operations per sample.

**About 770 times more work.** For one drum. On one note.

That ratio is not a criticism of meshes; it is the price of not needing to know the
answer. But it is worth knowing before choosing.

### The uncomfortable finding

The lab produces a result worth sitting with, because it complicates the story.

**On the fundamental, the mesh is right.** Within a couple of percent once the damping
shift of module 7 is discounted. From a local rule it found the drum's pitch.

**On the higher partials, the mesh is worse than modal synthesis, and the reason is
specific.** The mesh's boundary is a polygon, not a circle. A polygon reflects in a way
that favours a few **diametral standing waves** — waves bouncing straight across the
diameter — over the membrane's true partials.

The lab measures the evidence: the mesh's upper peaks are evenly spaced, about 350 Hz
apart. The predicted spacing for a diametral round trip is 354 Hz. **The measured comb is
the diameter, not the membrane.**

This is exactly the defect Laird attacks in §4.1.3 with rimguides, and
`check_rimguides.py` measures the improvement: mean pitch error falls from 3.11 percent to
2.04 percent when stubs are attached.

So the naive story — *the mesh is better because it is more physical* — is wrong as
stated. **Given a circle, a mesh fumbles detail that a formula would hand over free.**

### Then why use a mesh at all?

Because real drums are not circles in the ways that matter.

- **A bearing edge** makes the rim a cone, not a plane. No closed form.
- **Two skins of different thickness** joined by a shell. No closed form.
- **A mallet resting on the surface** changes the boundary as it presses. No closed form.
- **Non-uniform tension**, which Laird lists in §8.4, makes the wave speed vary across
  the skin. No closed form.
- **Coupling to the air inside** joins a 2D problem to a 3D one. No closed form.

Every one of those is natural in a mesh and awkward or impossible in modal synthesis. And
every one of them is part of what makes a real drum sound like a real drum.

**Laird's bet is that the interesting drums are the ones without closed forms.** That is
the argument of the whole thesis, and it is not a claim that meshes are more accurate. It
is a claim about which problems have answers.

### The lesson about methods

Three things worth carrying away.

**A method is a bet about what you know.** Modal synthesis assumes you can write the
answer down. A mesh assumes you cannot but can afford to search. Neither assumption is
universally right.

**Accuracy on a test case does not predict usefulness.** A mesh does worse than a formula
on a circle. That tells you nothing about a bearing edge, where the formula does not exist
at all.

**Cost is the exchange rate.** The 770-fold ratio is what you pay for not needing
foreknowledge. Whether it is worth it depends entirely on whether you have the knowledge,
which is a question about your problem and not about the methods.

### A hybrid is the practical answer

Real software does not choose one. It uses modal synthesis for the parts it can solve and
sampling or meshes for the parts it cannot, and switches by register. Laird's §2.2 surveys
five techniques because a working modeller needs a repertoire, not a favourite.

---

## Questions and answers

**Q1.** Write modal synthesis in one line. What information does that line require?

$\;$

**A1.** $y = \sum A_k e^{-t/\tau_k}\sin(2\pi f_k t + \phi_k)$. It requires every partial's
pitch, amplitude, decay and phase. All four must be known in advance, which means the
instrument's patterns must be solvable.

**Q2.** Why is the mesh's upper spectrum evenly spaced, and why does that matter?

$\;$

**A2.** Because a polygonal boundary supports waves bouncing straight across the diameter,
and a fixed path length gives evenly spaced resonances. It matters because even spacing is
the signature of a one-dimensional path, not a two-dimensional membrane, so the mesh is
producing the wrong kind of sound up there. It is the audible cost of a jagged edge.

**Q3.** Why is modal synthesis unable to model a bearing edge?

$\;$

**A3.** Because a bearing edge makes the boundary a cone rather than a circle, so the
pattern shapes are no longer drum-rim crossings and there is no formula for their pitches.
You would have to solve the pattern problem numerically first, at which point you have
most of the work of a mesh without its flexibility.

**Q4.** The mesh costs 770 times more. Give one situation where that is clearly worth it
and one where it clearly is not.

$\;$

**A4.** Worth it: a drum with a bearing edge, two skins and an air cavity, where no closed
form exists and a mesh is the only tractable route. Not worth it: a simple circular
membrane being modelled for a test, where module 6's formula gives seven pitches exactly
and nineteen operations per sample suffice.

**Q5.** A mesh is less accurate than a formula on a circle. Does that mean meshes are
worse?

$\;$

**A5.** No. It means the formula is better where the formula applies. On a circle the
formula is exact by construction and the mesh is approximating; on a bearing edge the
formula does not exist. Comparing them on a circle measures the size of the approximation,
not the value of the method.

**Q6.** Why does the mesh's fundamental sit about twenty percent flat in the lab?

$\;$

**A6.** Mostly the filter-delay effect from module 7. The treble drain sits inside the
mesh's loop, so it delays every partial and lowers every pitch. `render_audio.py` measures
the same shift and shows the undamped pitch landing within one percent of prediction,
which isolates the cause. It is the same trap capstone C2 documents, in a higher dimension.

**Q7.** What does "emergent behaviour" mean here, and why is it both the mesh's strength
and its weakness?

$\;$

**A7.** It means the output follows from the rule without being put in by hand. It is a
strength because a rule you did not design the answer for can produce the right answer
anyway, which is how the fundamental comes out correct. It is a weakness because it can
also produce the wrong answer, which is how the diametral comb appears. Modal synthesis has
neither property: it gives exactly what you asked for and nothing else.

**Q8.** If you were building a commercial drum plug-in, which would you use?

$\;$

**A8.** Probably a hybrid, and Laird's §2.2 survey is the reason the question is even
answerable. Modal synthesis or sample layers for the body, where the pitches are known,
and a mesh or a nonlinear model for the attack and the mallet interaction, where they are
not. The engineering choice follows from which parts of the sound have closed forms, which
is a fact about drums rather than about software.

**Q9.** What is the single most important difference between the two methods?

$\;$

**A9.** What they treat as given. Modal synthesis takes the spectrum as input, so it can
only produce spectra somebody already derived. A mesh takes a local rule as input, so it
can produce behaviour nobody anticipated, including behaviour you did not want. That single
difference explains the cost, the accuracy on circles, and the flexibility on everything
else.

---

## Numerical sanity check

`labs/check_modal.py` builds the same drum both ways:

```
Modal synthesis
   partials computed        6
   operations per sample    about 18 (three per partial)
   peaks in the output      [271.5 432.  579.5 622.5 719.5 791.5]

Waveguide mesh
   nodes simulated          1733
   operations per sample    about 13864 (eight per node)
   peaks in the output      [ 218.   585.5  929.  1277.  1616.5]
```

The modal peaks are exactly its input pitches, which is the method working as designed.
The mesh's lowest peak is in the right region once the damping shift is accounted for.

Then the diagnostic, which is the interesting part:

```
   The remaining peaks are evenly spaced, about 350 Hz apart.
   Even spacing is the signature of a one-dimensional path, not of a
   two-dimensional membrane: it is the round trip across the diameter.
   Predicted comb spacing from a diametral path:
      c / (2R) = 354 Hz
```

Measured 350, predicted 354. The mesh is producing a diameter's standing waves, not a
membrane's partials, because its boundary is a polygon. That is the defect rimguides fix.

And the cost:

```
   cost ratio               770 times more work for the mesh
```

Run it yourself:

```powershell
.\.venv\Scripts\python.exe labs\check_modal.py
```

---

Back to: [course index](index.md) · [README](../README.md)