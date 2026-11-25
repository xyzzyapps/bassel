# M12. Matrices and rotation

**Thesis anchor:** §5.2.2 (circulant matrices to rotate wavefronts, equations
5.2.1 to 5.2.9), appendix B.5 (the discrete transform used to build them).

## Names you will meet

- **Matrix**: a grid of numbers that transforms a list into another list.
- **Vector**: a list of numbers.
- **Matrix multiplication**: combining a grid and a list, or two grids.
- **Eigenvalue** and **eigenvector**: a special scale factor and its special
  direction that a matrix leaves pointing the same way.
- **Circulant matrix**: a grid where each row is the previous row shifted along.
- **Diagonalisation**: rewriting a matrix as pure scaling, by choosing better
  directions.
- **Orthogonal / unitary**: transformations that preserve length.

Plain words after this box: **grid of numbers**, **stretch factor**, **shifted
rows**, **turn without loss**.

---

## The idea

### The problem this module solves

Chapter 5 of the thesis has an unusual requirement. The air inside a drum is
modelled by a 3D mesh, and the drum's interior has a lacquer coating that causes
sound to **spread sideways** as it travels: energy that arrives going one way
leaves going several ways.

Laird calls this **diffusion**, and it is a real physical effect of the coating
(§5.2.1). To model it, he needs to take a wave arriving at a node in one direction
and redistribute it among the node's ports so that it leaves going in a *rotated*
direction.

And it must not lose energy while doing so. Otherwise the drum would fade too
fast for the wrong reason, and the decay modelling of M7 would be swamped by an
artefact.

That is a precise mathematical problem: **rotate a pattern of values among $N$
directions, preserving total energy.** Matrices are the tool.

### A grid of numbers, and what it does to a list

A matrix is a grid. Multiplying it by a list produces a new list, where each new
entry is a combination of the old ones:

$$\begin{pmatrix} a & b \\ c & d\end{pmatrix}
\begin{pmatrix} x \\ y\end{pmatrix}
= \begin{pmatrix} ax + by \\ cx + dy\end{pmatrix}$$

Read it as: **each output entry is a recipe of input entries.** Two lines in the
thesis use exactly this, with three, four, or five entries.

The reason matrices are the right language here, rather than just writing out the
combinations, is that they have a theory: you can ask what a grid *does* rather
than what each number is.

### The shifted-rows idea

Here is the specific kind of grid Laird uses, and it is chosen for a reason.

A **circulant** matrix is one where every row is the previous row, shifted along
by one, wrapping round at the end:

$$M = \begin{pmatrix}
x_0 & x_1 & x_2 & \cdots & x_{N-1}\\
x_{N-1} & x_0 & x_1 & \cdots & x_{N-2}\\
x_{N-2} & x_{N-1} & x_0 & \cdots & x_{N-3}\\
\vdots & & & \ddots & \vdots\\
x_1 & x_2 & x_3 & \cdots & x_0
\end{pmatrix}$$

his equation 5.2.5.

Why would you want that? Because of the physics. The node's ports are arranged in
a circle. Whatever processing you do must treat them all the same way, just
rotated. If port 1 gets treatment $x_1$ while port 2 gets $x_2$, then port 2 must
get treatment $x_1$ relative to port 3, and so on.

**A circulant matrix encodes "the same rule for every port, applied with a
rotation."** That is exactly the symmetry the problem has, which is why this
particular structure appears.

### The stretch factors, and why they make life easy

Now the beautiful part, and the reason this module exists.

For a general grid, finding what it does requires a search over special directions.
But for a circulant grid, the **stretch factors** are trivially related to the first
row: they are its ingredient list.

That is Laird's sentence: "For a circulant matrix in particular, calculating the
coefficients is easy; the discrete inverse Fourier transform of the eigenvalues
computes the first row of the matrix." (His word for the recipe finder is the
discrete Fourier transform; his word for stretch factor is eigenvalue.)

So the workflow is upside down from the usual one:

1. **Decide what stretch factors you want** (which is easy, because they control
   the behaviour directly).
2. **Use the recipe-finder's inverse** (M8) to turn them into the first row.
3. **Build the shifted rows** from that first row.

No matrix inversion, no solving. The recipe finder does the hard work, and it is
fast.

### Rotation as a set of stretch factors

Now: which stretch factors produce a rotation?

The answer is elegant. In the ingredient list of a circular pattern of $N$ ports,
entry $k$ represents "which spatial harmonic this is". To rotate the pattern by
angle $\alpha$, you want:

- entry 0 (the average, or zero-frequency part) unchanged, because rotation does
  not change an average;
- entry 1 advanced in phase by $\alpha$;
- entry 2 advanced by $2\alpha$, because it is the second harmonic and rotates
  twice as fast;
- entry $N-k$ advanced by $-k\alpha$, going the other way.

So the stretch factors are

$$\lambda_k = e^{j k \alpha}$$

which are exactly a set of **roots of unity** from M2, scaled by the angle.

Laird writes them out for the specific cases he needs:

$$N=3:\quad \lambda = \left[1,\ e^{j\alpha},\ e^{-j\alpha}\right]$$
$$N=4:\quad \lambda = \left[1,\ e^{j\alpha},\ -1,\ e^{-j\alpha}\right]$$
$$N=5:\quad \lambda = \left[1,\ e^{j\alpha},\ e^{j2\alpha},\ e^{-j2\alpha},\ e^{-j\alpha}\right]$$

his equations 5.2.6 to 5.2.8.

Look at the $N = 4$ case, because it is instructive. There is a $-1$ in the middle.
Why? Because for an even number of ports there is a harmonic that is its own
opposite: rotating it by any angle flips its sign, since it has half a wave per
port. Laird handles this by simply setting it to $-1$, which is the only choice
that preserves length. The odd cases have no such awkwardness, which is part of why
he prefers odd port counts for this purpose.

### Why every stretch factor has length one

Every entry in those lists is $e^{j(\text{something})}$, and from M2 a spinning
arrow always has length one.

That is the **lossless** guarantee. If every stretch factor has length one, then no
component of the signal is amplified or attenuated; the transformation is a pure
turn. Laird states it as a stability requirement: "The stability of any matrix can
be ensured by distributing the eigenvalues of its coefficients along the unit
circle." (Stretch factors, in this course's words.)

Compare M7, where for a lossy filter he wanted the stretch factors **inside** the
circle. Here he wants them **exactly on** it. Same machinery, opposite intent. That
contrast is worth holding onto: the circle is the boundary between "decays" and
"explodes", and where you put your stretch factors is a design decision, not a
mathematical accident.

### The rotation is only exact if the ports are evenly spaced

One honest caveat, which Laird devotes §5.2.3 to, and which is worth understanding
because it shows the difference between a clean model and a real mesh.

The mathematics above assumes the node's ports are **evenly spaced around a
circle**. In the interior of a triangular mesh they are: six ports, 60 degrees
apart. Perfect.

But at the mesh's **edge**, a node has fewer ports, and they are not evenly
distributed. Maybe four ports, clustered on one side because the other side is
outside the mesh. Then the rotation is wrong, because the assumed symmetry does not
hold.

Laird's fix is to consider two domains at once: the **real** case (the ports the
node actually has) and the **ideal** case (evenly distributed, used for the
arithmetic). He says the discrepancy "generally increased for the larger values of
rotation but was kept small when the boundary nodes were well described with a
greater number of connecting waveguides."

In plain words: **the trick works well in the interior and degrades at the edge,
and you can control the degradation by keeping edge nodes well connected.** That is
an honest engineering statement, and it is the same pattern as the rimguides of
M10: fix the geometry as far as you can, then quantify what is left.

### Where matrices appear elsewhere in the thesis

Two other places, briefly, so you recognise them:

**Rotating a wavefront within a mesh (§5.2.2, equations 5.2.1 to 5.2.4).** A plane
wave is written as a sum of vectors whose directions span a circle. Laird's
equations give the magnitudes so the sum points the desired way. That is vector
arithmetic, and it is what the circulant matrix then acts on.

**The diffusion model (§5.2.4).** Once the rotation machinery exists, diffusion is
just "apply a small rotation, repeatedly, varying the angle". Laird's figure 5.14
area shows the diffusion angle ramped up and back down over a sound, giving the
characteristic spreading of a coated drum.

---

## Questions and answers

**Q1.** Multiply $\begin{pmatrix}1 & 2\\ 0 & 1\end{pmatrix}$ by
$\begin{pmatrix}3\\ 4\end{pmatrix}$. What did the grid do?

$\;$

**A1.** $\begin{pmatrix}11\\ 4\end{pmatrix}$. The second entry is untouched, the
first gained twice the second. So this grid is an "add a multiple of the second to
the first" operation, a shear.

$\;$

**Q2.** Why must a circulant matrix's first row and later rows be related by
shifting?

$\;$

**A2.** Because the physical situation has rotational symmetry. All ports must get
the same treatment, just rotated. Shifting the row by one is exactly "the same rule
applied one port along", so the symmetry of the grid encodes the symmetry of the
problem.

$\;$

**Q3.** For $N = 3$, what rotation do stretch factors
$[1, e^{j\pi/6}, e^{-j\pi/6}]$ produce?

$\;$

**A3.** A rotation of $\pi/6$ radians, which is 30 degrees, since the phase advance
of the first harmonic is the rotation angle. The third entry is the conjugate, as
required for a real result.

$\;$

**Q4.** Why does the $N = 4$ list contain $-1$?

$\;$

**A4.** Because with an even port count there is a harmonic that is its own
opposite: half a wave per port. Rotating it by any angle flips its sign, so the
only length-preserving choice is $-1$. It is the even-case awkwardness that odd
port counts avoid.

$\;$

**Q5.** What would happen to a drum model if you used stretch factors slightly
outside the circle, say length 1.01?

$\;$

**A5.** Each diffusion step would amplify by 1 percent. Applied repeatedly, and
combined with the feedback of a mesh, the energy would grow without limit until the
arithmetic overflows. In audio terms: a loud bang, then silence. This is why "on
the circle" is a hard requirement rather than a preference.

$\;$

**Q6.** Why does the recipe finder make this easy?

$\;$

**A6.** Because the relationship between a circulant matrix's stretch factors and
its first row is exactly the recipe-finder relationship. So instead of solving an
search for the row, you take the ingredient list you designed and find
its inverse, which is one fast transform. Laird notes this is why the method is
practical: without it, finding the coefficients would be a messy numerical
problem.

$\;$

**Q7.** What is the difference between "on the unit circle" in M7 and here?

$\;$

**A7.** In M7 the circle is a *boundary*: being inside means safe decay, so
"inside" is what you want. Here the circle is a *target*: being on it means zero
loss, which is what a diffusion must have. Same circle, different intent. The
general rule is that the position of a stretch factor relative to the circle tells
you whether that mode decays, persists, or grows.

$\;$

**Q8.** Laird's rotation is exact in the interior of the mesh and approximate at
the edge. Why, and what does he do about it?

$\;$

**A8.** Because the mathematics assumes evenly-spaced ports. Interior nodes have
six ports at 60 degrees, which is exactly even; edge nodes have fewer, unevenly
spread. He handles it by explicitly separating the "real" port layout from the
"ideal" one used for arithmetic, computing a correction between them, and noting
that the error grows with rotation angle but shrinks when edge nodes have more
connections.

$\;$

**Q9.** A student implements the diffusion with stretch factors of length one but
the sound decays faster than expected. What should they suspect?

$\;$

**A9.** Not the rotation. Length-one stretch factors guarantee no loss *in the
rotation step*. The decay must come from somewhere else: the treble drain (which is
supposed to lose energy), a rimguide stubbornness mismatch, or a boundary condition
that is absorbing more than it should. Localising which component loses energy is
the debugging skill, and it is best done by testing each component in isolation, as
the labs do.

---

## Numerical sanity check

The lossless property is easy to confirm. Every stretch factor has length one, and
the resulting matrix preserves total energy:

```powershell
.\.venv\Scripts\python.exe -c "import numpy as np; a=0.4; lam=np.array([1,np.exp(1j*a),np.exp(-1j*a)]); row=np.fft.ifft(lam).real; print('first row', np.round(row,4)); M=np.array([[row[0],row[1],row[2]],[row[2],row[0],row[1]],[row[1],row[2],row[0]]]); v=np.random.randn(3); print('energy in ',round(float(v@v),6)); print('energy out',round(float((M@v)@(M@v)),6))"
```

```
first row [ 0.9474 -0.1985  0.2511]
energy in  2.619684
energy out 2.619684
```

The first line is the recipe finder's inverse applied to the rotation factors,
giving the matrix's first row. The energy check prints the same number twice: the
transformation preserves energy, which is the losslessness guarantee. Note the row
also sums to one, so a uniform field is left unchanged: a rotation cannot alter a
constant.

For the rotation itself, the clearest check is that applying the matrix twice gives
a rotation by twice the angle. A rotation preserves the sum, so summing the entries
of the transformed vector is a good fingerprint:

```powershell
.\.venv\Scripts\python.exe -c "import numpy as np; a=0.3; lam=np.array([1,np.exp(1j*a),np.exp(-1j*a)]); row=np.fft.ifft(lam).real; M=np.array([[row[0],row[1],row[2]],[row[2],row[0],row[1]],[row[1],row[2],row[0]]]); v=np.array([1.0,0.0,0.0]); [print(f'{k} application(s): {np.round(np.linalg.matrix_power(M,k)@v,4)}  sum {float((np.linalg.matrix_power(M,k)@v).sum()):.6f}') for k in (1,2,3)]"
```

Every application preserves the sum at exactly `1.0`, while the entries move around:
that is a turn, not a change of size. And the pattern of entries rotates rather than
jumping, confirming the construction behaves as a rotation rather than something
merely energy-preserving.

---

Next: [M13. Impacts](M13-impacts.md)