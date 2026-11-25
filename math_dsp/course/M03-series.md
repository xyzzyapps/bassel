# M3. Series, and the leftover tail

**Thesis anchor:** appendix B.2 (quadratic solution), appendix F.2.3 (the long
quadratic rearrangement in equations F.40 to F.47).

## Names you will meet

- **Series**: a sum of many terms, usually infinitely many.
- **Geometric series**: a sum where each term is the previous term times a fixed
  ratio.
- **Taylor series**: expressing a function as a sum of powers, centred on a
  point.
- **Truncation error**: what you lose by stopping a series early.
- **Remainder**: the leftover tail you did not keep.
- **Order of an approximation**: how fast the leftover tail shrinks. Written
  $O(h^2)$ and spoken "on the order of $h$-squared".

Plain words after this box: **sum**, **leftover tail**, and "how fast the
leftover tail shrinks".

---

## The idea

### Why series matter for a drum

Three places in this course need series, and each would be blocked without them.

1. **Turning a curve into a straight line.** Over a very short distance a curved
   string looks straight. The Taylor series makes "very short" precise, and that
   is how the wave equation is derived in module 5.
2. **Working out how accurate a grid model is.** A finite difference replaces a
   slot (a rate of change) with a difference of neighbouring values. The Taylor
   series says exactly how much error that substitution introduces. That is
   module 11, and it is where the phrase "grid error" comes from.
3. **Designing a filter coefficient.** Laird's equation F.42 to F.47 is a
   quadratic rearranged step by step. It looks intimidating and is nothing more
   than collecting terms. Module 7 walks it.

### The geometric series, and why it makes loops stable

Add a ratio repeatedly:

$$1 + r + r^2 + r^3 + \cdots = \frac{1}{1 - r}, \quad\text{provided } |r| < 1$$

The condition $|r| < 1$ is the whole story. If each term is smaller than the
last, the sum settles to a finite number. If not, it runs away.

This one fact is why every filter in this course has a stability condition. A
feedback loop multiplies its output by some factor each time round. If that
factor is below one, the sum of all the round trips is finite, and the filter is
safe. If it is at or above one, the round trips add up forever and the model
explodes.

Laird states the condition for his filters as $-1 < a < 1$ (appendix F.2.3, and
again in §4.1.3). That is the geometric series condition in disguise: the
filter's feedback coefficient must be smaller than one.

### Deriving it once, so you own it

Let $S = 1 + r + r^2 + \cdots$. Multiply both sides by $r$:

$$rS = r + r^2 + r^3 + \cdots$$

Now subtract:

$$S - rS = 1 \quad\Longrightarrow\quad S(1 - r) = 1 \quad\Longrightarrow\quad S = \frac{1}{1-r}$$

That is the entire derivation, and it is worth memorising because you will use
it in module 7 to explain why a filter's total response is $1/(1 + az^{-1})$.

### Taylor series: turning a function into a pile of powers

Near a point $x_0$:

$$f(x_0 + h) = f(x_0) + h\,f'(x_0) + \frac{h^2}{2}f''(x_0) + \frac{h^3}{6}f'''(x_0) + \cdots$$

Read it as a recipe. The first term is the value where you are. The second adds
the slope times the distance, which is the straight-line estimate. The third
corrects for curvature. The fourth corrects for the way the curvature changes.
Each term is a smaller correction than the last, provided $h$ is small.

The three you will use by name:

$$e^{j\theta} = 1 + j\theta - \frac{\theta^2}{2} - j\frac{\theta^3}{6} + \cdots$$
$$\sin\theta = \theta - \frac{\theta^3}{6} + \frac{\theta^5}{120} - \cdots$$
$$\cos\theta = 1 - \frac{\theta^2}{2} + \frac{\theta^4}{24} - \cdots$$

The first is Euler's formula written as a series, and if you split it into real
and imaginary parts you get the other two. That is where they come from.

### The leftover tail, and how to talk about its size

You never keep all the terms. You keep some and throw the rest away. The part
you throw away is the **leftover tail**.

Rather than computing it, we describe how big it is. Write

$$f(x_0 + h) = f(x_0) + h f'(x_0) + O(h^2)$$

The $O(h^2)$ means "plus a leftover whose size is comparable to $h^2$, and
smaller if $h$ is smaller". If $h = 0.01$, then $h^2 = 0.0001$, a hundred times
smaller. That is the sense in which the approximation is good.

**The important skill is reading the order.** Bigger power means the leftover
vanishes faster as you shrink $h$. So an $O(h^2)$ method is much better than an
$O(h)$ method, and this is why module 11 prefers centred differences (which are
$O(h^2)$) over one-sided ones (which are only $O(h)$).

### The symmmetry trick that buys you an extra order

Suppose you want the slope at a point, using the values either side of it. The
one-sided version uses the Taylor series forward, and its leftover is $O(h)$.
The two-sided version subtracts the forward and backward expansions:

$$f(x+h) - f(x-h) = 2h f'(x) + \frac{h^3}{3}f'''(x) + \cdots$$

and the $h^2$ terms cancel. Divide by $2h$:

$$f'(x) \approx \frac{f(x+h) - f(x-h)}{2h}, \quad\text{leftover } O(h^2)$$

Notice what happened. The even-order terms cancelled because they appear with
the same sign in both expansions. This "the error cancels by symmetry" trick
appears throughout numerical work and is worth recognising: whenever you see a
symmetric formula, suspect that something cancelled.

### The quadratic, collected carefully

Laird's equations F.40 to F.47 rearrange a quadratic to solve for a filter
coefficient. The wall of algebra looks alarming. Here is what it actually is:

Start from $G^2 (1 + 2a\cos\omega + a^2) = 1 + 2a + a^2$ (his F.40). Collect
powers of $a$:

$$(G^2 - 1)a^2 + 2(G^2\cos\omega - 1)a + (G^2 - 1) = 0$$

That is a quadratic in $a$. Apply the formula from M2. Then simplify the
discriminant by factoring, and you reach his F.47. Every line between is
collecting terms and factoring, no cleverness required.

The reason it is worth doing once by hand is that the same shape recurs: filter
design always ends as "solve a quadratic, keep the stable root". Capstone C2
does exactly this and checks it numerically.

---

## Questions and answers

**Q1.** Sum $1 + 0.5 + 0.25 + 0.125 + \cdots$.

$\;$

**A1.** $r = 0.5$, so the sum is $1/(1 - 0.5) = 2$. Check the partial sums:
1, 1.5, 1.75, 1.875, creeping to 2.

$\;$

**Q2.** What does the geometric series say about a feedback loop with gain
0.99 per round trip?

$\;$

**A2.** The total of all round trips is $1/(1 - 0.99) = 100$ times the first
one. So an impulse decays away but the *total energy* that passes is a hundred
times one impulse. With gain 1.0 the total is infinite, which is why exactly 1.0
is the boundary between "safe" and "runs forever".

$\;$

**Q3.** Use the series to find $\sin(0.1)$ to four decimal places.

$\;$

**A3.** $\theta = 0.1$, so $\theta^3/6 = 0.001/6 = 0.0001667$, and
$\theta^5/120 = 8.3 \times 10^{-8}$, negligible. So
$\sin(0.1) \approx 0.1 - 0.0001667 = 0.0998333$. The true value is
$0.0998334$. Four decimals, from two terms.

$\;$

**Q4.** What is the leftover tail after two terms of the cosine series, at
$\theta = 0.2$?

$\;$

**A4.** The next term is $\theta^4/24 = 0.0016/24 = 6.7\times 10^{-5}$. So the
leftover is about $0.000067$, meaning the two-term cosine is good to four decimal
places at that angle. That is why small-angle approximations work so well.

$\;$

**Q5.** Prove that the two-sided slope formula has a leftover of order $h^2$,
by writing out both expansions and subtracting.

$\;$

**A5.** Forward: $f(x+h) = f + hf' + \frac{h^2}{2}f'' + \frac{h^3}{6}f''' + \cdots$
Backward: $f(x-h) = f - hf' + \frac{h^2}{2}f'' - \frac{h^3}{6}f''' + \cdots$
Subtract: $f(x+h) - f(x-h) = 2hf' + \frac{h^3}{3}f''' + \cdots$
The $f$ terms cancel (same sign) and the $f''$ terms cancel (opposite sign).
Divide by $2h$ and the leading leftover is $\frac{h^2}{6}f'''$, which is
$O(h^2)$. Confirmed.

$\;$

**Q6.** In Laird's filter quadratic, why are the first and last coefficients
equal?

$\;$

**A6.** Both are $G^2 - 1$. That symmetry means the two roots multiply to
$(G^2-1)/(G^2-1) = 1$. So the roots are a reciprocal pair: if one is $a$, the
other is $1/a$. Exactly one of them has size below one (unless both are exactly
one, the degenerate case). That is *why* there is always exactly one stable
choice, and why Laird can say "there will be only one coefficient that gives a
stable filter". The stability is not luck; it falls out of the symmetry of the
quadratic.

$\;$

**Q7.** A model's spatial error goes as $O(h^2)$ with $h = 1/50$. How much does
the error change if you double the resolution to $h = 1/100$?

$\;$

**A7.** It falls by a factor of four, since $(1/100)^2$ is a quarter of
$(1/50)^2$. This is the practical meaning of the order: doubling resolution
quartering the error is the signature of a second-order method. Module 11 uses
this to explain why Laird's mesh gives about three percent accuracy rather than
thirty.

---

## Numerical sanity check

Check the geometric series and the truncated sine against reality:

```powershell
.\.venv\Scripts\python.exe -c "print(sum(0.5**k for k in range(60)))"
```

Prints `2.0` to the last digit your machine carries.

```powershell
.\.venv\Scripts\python.exe -c "import math; t=0.1; print(t-t**3/6, math.sin(t), abs(math.sin(t)-(t-t**3/6)))"
```

Prints `0.09983333333333333 0.09983341664682815 8.33e-08`. The two-term series is
wrong by eight parts in a hundred million. That is the leftover tail, measured.

For the reciprocal-roots claim in Q6:

```powershell
.\.venv\Scripts\python.exe -c "import numpy as np; G=0.99; w=0.1; q=[G*G-1, 2*(G*G*np.cos(w)-1), G*G-1]; r=np.roots(q); print(r, r[0]*r[1])"
```

The product prints as `1.0`, confirming the roots are reciprocals and that only
one can be inside the unit circle.

---

Next: [M4. Changing several things at once](M04-multivariable.md)