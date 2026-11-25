# M10. Networks of junctions

**Thesis anchor:** §3.7.1 (scattering junctions), §3.8 (stubbornness), appendix D
(the lossless series junction), §4.1.5 (2D stubbornness), §6.1 (joining meshes).

## Names you will meet

- **Scattering junction**: a point where several waveguides meet, which takes in
  waves and redistributes them without loss.
- **Series junction**: a junction where all the connected parts move together.
- **Continuity condition**: the parts at a junction share a velocity.
- **Equilibrium condition**: the forces at a junction sum to zero.
- **Port**: one connection into a junction.
- **Impedance**, $R$: stubbornness.
- **Reflection** and **transmission**: the two things that can happen at a
  boundary.

Plain words after this box: **junction**, **port**, **stubbornness**, "the pull
balances".

---

## The idea

### From one line to a web

A single waveguide is two delay lines (M5): a shape going right and a shape going
left. That models a string, or a tube, or a single direction of travel.

But a membrane is not a single line. It is a sheet, and a wave on it travels in
whatever direction it likes. To model a sheet you must join many short waveguides
into a **mesh**, and where they meet you need to decide what happens.

That decision is the **junction**, and it is the most beautiful bit of the whole
thesis, because it is so simple that it is almost embarrassing.

### Two statements and their consequences

At a junction where several guide ends meet, two things must be true.

**Statement one: everything there moves together.** The connection is rigid; you
cannot have one guide's end moving up while another's moves down at the same
point. In Laird's notation, all the velocities equal one shared velocity:

$$v_i = v_j \quad\text{for every port } i$$

his equation 3.7.1.

**Statement two: the pulls balance.** There is no external force at the junction
itself, so whatever pull the guides exert must sum to zero:

$$\sum_i f_i = 0$$

his equation 3.7.2. (He writes $\Sigma f_i$ over the $N$ connected guides.)

Those are just Newton's laws applied to a point of zero mass. No cleverness.

### The step where stubbornness enters

Each port carries a wave *arriving* and a wave *leaving*. Call the arriving one
$v_i^+$ and the leaving one $v_i^-$.

The pull from a port relates its velocity to its force through its stubbornness:

$$f_i = R_i v_i^+ \quad\text{and}\quad f_i = -R_i v_i^-$$

Note the **minus sign** on the leaving wave. It is there because a wave travelling
away pushes in the opposite direction to one travelling toward the junction. Laird
makes a point of this: "Notice that there is an inversion for waves travelling to
the left... This is because the direction of force is now opposite to the
direction of wave travel."

That single sign is the source of all the reflection behaviour. If you lose it,
boundaries stop reflecting correctly and your model slowly leaks energy or
explodes.

### The result

Substitute both statements into both conditions and eliminate the unknown shared
velocity. What survives is Laird's equation 3.7.5:

$$v_j = \frac{2 \sum_i R_i v_i^+}{\sum_i R_i}
\qquad\text{and}\qquad
v_i^- = v_j - v_i^+$$

Read the first as: the junction's velocity is a **weighted average** of what
arrives, weighted by stubbornness, doubled. Read the second as: whatever leaves a
port is whatever the junction is doing, minus what arrived there.

The second line is worth saying aloud: **what leaves is the correction you need
to bring that port up to the junction's velocity.** If a port arrived slower than
the junction now moves, it sends out more to catch up. If faster, it sends out
less, which can be negative (a reversal).

### The equal-stubbornness case, which is the heart of it

Now the simplification that makes Laird's meshes work.

Suppose every port has the same stubbornness. Then the $R$s cancel and

$$v_j = \frac{2}{N}\sum_{i} v_i^+
\qquad\Rightarrow\qquad
v_i^- = \frac{2}{N}\sum_i v_i^+ - v_i^+$$

Look at what this says for a junction with $N$ identical ports:

**The junction's velocity is twice the average of what arrives.**

That is it. That is the whole mesh algorithm. No stubbornness, no geometry, no
trigonometry. **Add your neighbours, double the average, subtract yourself.**

Let us make that concrete for the triangular mesh Laird chooses for the drumskin.
Each node has six neighbours. Then

$$v_j = \frac{2}{6}\sum_{\text{6 neighbours}} v_i = \frac{1}{3}\sum v_i$$

So each node's new value is **one third of the sum of its six neighbours**, minus
its own previous value (because $v_j - v_i$ with the wave bookkeeping across a
time step gives the standard second-order form).

In code, for a whole mesh at once, that is a few array operations per sample. This
is why a waveguide mesh is so cheap, and it is why capstone C3 can run 1,443 nodes
for 1,400 steps in under a second in Python.

### Why equal stubbornness is the right choice

You might ask: why force all the ports to be equally stubborn? Because that is
what makes the mesh behave like a **uniform material**.

A membrane is the same everywhere. So every cell must present the same
stubbornness to its neighbours, or waves would speed up and slow down as they
crossed cell boundaries, which is nonsense for a uniform sheet.

This is exactly why Laird has to fuss about edge nodes in §4.1.3. A node at the
edge has fewer than six neighbours: maybe four. Its stubbornness would therefore
be lower, and waves would reflect off it wrongly.

His fix is the natural one: **add a fake connection to make up the difference.**
"Consider an edge-most node with $n$ waveguides attached, each of impedance $R$.
If the nodes within the mesh have $N$ waveguides attached, then this edge node
should have a rimguide of impedance $R(N-n)$ appended, to preserve the total
impedance of $R$ times $N$." (Laird's word for stubbornness is impedance; the
quotation keeps his wording, but throughout this course that quantity is
stubbornness.)

That is what a **rimguide** is: a stub that pretends to be the neighbours the
node does not have. It reflects waves back (clamped boundary) and its length is
tuned so that the round trip is right.

Once you see rimguides as "making up the missing stubbornness", the whole of
§4.1.3 becomes readable. He is not inventing an exotic device; he is fixing an
accounting discrepancy.

### The circular boundary problem

There is a second, deeper difficulty at the edge, and it is worth understanding
because it is a recurring theme.

A real drum is a circle. A mesh made of triangles cannot be a circle: its
boundary is a jagged polygon. Laird puts it bluntly: "this will only approximate
the boundary shape as not all nodes will lie on this boundary, giving the model a
jagged edge."

So the model's effective radius depends on which direction you measure, which
means its pitches are not quite right, which means the model is subtly
direction-dependent.

His solution is to accept the jaggedness and **compensate with rimguide length**.
For each edge node, work out how far that node's direction falls short of the
true circle, and make its rimguide correspondingly longer. His equations 4.1.7 to
4.1.9 do exactly this:

$$\tau(\omega) = 2 r f_s c(\omega) - (\text{jagged diameter at that angle})$$

In plain words: **the total round trip to the edge and back must equal the ideal
value, so whatever the jagged boundary lacks, the stub makes up.**

That is a genuinely elegant idea, and it is the kind of thing that is obvious in
hindsight and hard to invent. It also explains why his triangular mesh choice
matters: a triangular mesh's jaggedness is more nearly circular than a square
mesh's, so it needs less correction.

### Joining two different materials

The last piece: what happens when you join two meshes of different stubbornness?
This is §6.1, and it is where a drum gets interesting, because the skin (slow,
stubborn) meets the air (fast, not very stubborn).

The rule is the same as the equal case, but now the $R$s do not cancel:

$$v_j = \frac{2 \sum_i R_i v_i^+}{\sum_i R_i}$$

So a junction is **always** a stubbornness-weighted average, doubled. When the
stubbornnesses are equal it collapses to the simple form; when they differ, the
stiffer material dominates the shared velocity. That is physically right: push a
soft thing against a hard thing and the pair moves at nearly the hard thing's
speed.

At an interface between two meshes, Laird scales the connecting guides so the
total stubbornness matches. His equation 6.1.1:

$$R_{\text{connection}} = \frac{R_1}{M N}(N - n)$$

where $R_1$ is the coarse mesh's stubbornness, $N$ the port count inside it, $n$
the ports the edge node actually has, and $M$ the number of connectors arriving
at that node. Every symbol is doing bookkeeping: divide the shortfall by the
number of connectors, so they share the job.

He then measures the result and reports "a very small reflection". That is the
proof the matching worked: mismatched stubbornness would reflect strongly, and a
small reflection means the numbers were right.

### The 2D stubbornness, which had to be invented

One thing in this module is genuinely new research rather than textbook
engineering, and it is worth flagging.

For a string (1D) and for air (3D), stubbornness is standard:
$R = \mu c$ for a string, $Z = \rho c$ for air.

For a membrane there was nothing in the literature, for the reason from M5: a
point force on a sheet gives infinite acceleration, so there is no clean
point-wise definition.

Laird's §4.1.5 derives it from the geometry of one cell. The argument, in plain
words:

1. One cell of the mesh represents a hexagonal patch of real membrane.
2. That patch has a definite mass: volume density times thickness times area.
3. That mass is shared among the three strings that pass through the cell (since
   a triangular mesh cell is crossed by three of them).
4. Dividing gives each string's areal density.
5. Stubbornness is density times speed, as for any string.

The result, his equation 4.1.33:

$$R_{\text{guide}} = \frac{\rho b c}{6\sqrt{3} f_s}$$

Note what is in there: density $\rho$, thickness $b$, speed $c$, sample rate
$f_s$, and a factor $6\sqrt{3}$ which is pure hexagon geometry.

The important part is not the formula but the *method*: **when a quantity has no
standard definition, define it from the smallest repeating unit, then check the
answer against a case you already understand.** That is a transferable research
skill and it is why this section of the thesis is cited.

---

## Questions and answers

**Q1.** Four equal ports arrive with velocities 1, 2, 3, and 4. What is the
junction's velocity, and what leaves port one?

$\;$

**A1.** Sum is 10, so $v_j = 2 \times 10/4 = 5$. Then port one sends out
$5 - 1 = 4$. Notice it sends out more than arrived, because it has to catch up to
a junction moving faster than it.

$\;$

**Q2.** Six equal ports all arrive at 3. What is the junction's velocity, and what
leaves each port?

$\;$

**A2.** Sum is 18, $v_j = 2 \times 18/6 = 6$, and each sends out $6 - 3 = 3$,
which is the same as what arrived. So a uniform field is unchanged: no
disturbance, no reflection. This is the crucial consistency check, because a
uniform field must be invisible to the junction.

$\;$

**Q3.** Why is the junction velocity *twice* the weighted average, not just the
average?

$\;$

**A3.** Because the leaving wave is $v_j - v_i^+$, and we need the total flow to
balance. If $v_j$ were merely the average, a uniform field would produce zero
leaving waves, which would mean no propagation. The factor two makes a uniform
field pass through unchanged at full strength, which is what a lossless medium
must do. It is a consequence of the two conditions, not an extra assumption.

$\;$

**Q4.** A node inside a triangular mesh has six ports. An edge node has four.
What total stubbornness must the rimguide supply, and why?

$\;$

**A4.** Two ports' worth, so $2R$ if each port is $R$. The rimguide is scaled to
$R(N-n) = R(6-4) = 2R$. Otherwise the edge node would be less stubborn than its
neighbours and waves would reflect off it wrongly, creating a false boundary
before the true one.

$\;$

**Q5.** Why does a square mesh need more rimguide correction than a triangular
one?

$\;$

**A5.** Because a square lattice's boundary deviates further from a circle. Laird
notes the triangular mesh is "the densest 2D arrangement of nodes interconnected
by unit length waveguides", so its boundary tracks a circle more closely, so the
shortfall that rimguides must make up is smaller and more uniform.

$\;$

**Q6.** Two materials meet: one stubbornness 100, one stubbornness 300. A wave
arrives from the soft side at velocity 1. What fraction reflects?

$\;$

**A6.** For a junction of two ports, $v_j = 2(100 \times 1 + 300 \times 0)/(100+300)
= 0.5$. Then the soft side's reflection is $0.5 - 1 = -0.5$, so half the amplitude
reflects, flipped. And the hard side transmits $0.5 - 0 = 0.5$. Check: $1 = 0.5 +
0.5$ in the right sense, and energy is conserved. A large stubbornness mismatch
means strong reflection, which is why matching matters.

$\;$

**Q7.** In Laird's equation 6.1.1, why divide by $M$, the number of connectors?

$\;$

**A7.** Because the shortfall $R_1(N-n)/N$ must be shared among all $M$ connectors
that arrive at that node. If you gave each connector the full shortfall, the total
would be $M$ times too big and the interface would be far too stubborn, reflecting
almost everything. Division is the accounting.

$\;$

**Q8.** A student builds a mesh where edge nodes have no rimguides. What will they
hear?

$\;$

**A8.** A false boundary. The edge nodes are less stubborn than the interior, so
waves partly reflect there. The result is that the model behaves as if it had a
smaller, harder-edged boundary than intended, with the wrong pitches and spurious
ringing. It will sound metallic and out of tune. This is precisely the failure mode
rimguides exist to prevent.

$\;$

**Q9.** Why does the mesh update, "add neighbours, double the average, subtract
yourself", reproduce the wave equation?

$\;$

**A9.** Because it is the standard second-order finite difference for curviness
from M4, written in a different form. The sum of the six neighbours minus six
times yourself approximates the Laplacian times a grid constant; the doubling and
the time-step structure supply the second time slot. Module 11 makes the
equivalence explicit, and capstone C3 verifies it by measuring the resulting
pitches.

---

## Numerical sanity check

Verify the junction rule and its two crucial properties:

```powershell
.\.venv\Scripts\python.exe labs\check_dispersion.py 2>&1 | Select-Object -First 12
```

Its background-speed section prints that a triangle junction and a square junction
both settle to `0.707107` for slow waves, matching $1/\sqrt{2}$. That number comes
straight out of the junction rule, and it is the "slow-wave speed" that capstone
C3 uses to predict pitches.

Then check the uniform-field property from Q2 directly:

```powershell
.\.venv\Scripts\python.exe -c "v=[3.0]*6; vj=2*sum(v)/6; print(vj, [vj-x for x in v])"
```

It prints `6.0 [3.0, 3.0, 3.0, 3.0, 3.0, 3.0]`: a uniform field comes out unchanged.
That is the property that makes the mesh lossless, and it is the single most
important test of any junction implementation. If your mesh decays a uniform field,
your junction is wrong.

---

Next: [M11. Grids, error, and pitch-dependent speed](M11-numerics.md)