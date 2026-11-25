# C1. Capstone: predicting a drum's pitches

**Depends on:** M5, M6.
**Script:** `labs/check_membrane_modes.py`
**Thesis anchor:** Table 4.1, Table 4.2, §4.1.1.

## What you are doing

Take five properties of a drumskin. Predict seven pitches. Compare with the
thesis's measured table. Agree to better than a quarter of a percent.

This capstone is short on purpose. It is the first point in the course where you
can make a genuinely quantitative prediction and check it, and that moment is
worth having early.

---

## The inputs

From Table 4.1:

| quantity | symbol | value |
|---|---|---|
| material | | mylar |
| thickness | $b$ | 0.0003 m |
| radius | $r$ | 0.16 m |
| volume density | $\rho$ | 2072 kg/m³ |
| tension | $T$ | 3500 N/m |

From the radius and thickness, the areal density:

$$\mu = \rho b = 2072 \times 0.0003 = 0.6216\ \text{kg/m}^2$$

The thesis's Table 4.1 quotes 0.6217, a rounding difference in the fourth
decimal. Either value gives the same pitches to the precision that matters.

The wave speed:

$$c = \sqrt{\frac{T}{\mu}} = \sqrt{\frac{3500}{0.6216}} = 75.04\ \text{m/s}$$

---

## The prediction

For each pattern $(m,n)$, find the $n$-th crossing of the order-$m$ drum-rim
waviness, then

$$f_{mn} = \frac{j_{mn}\,c}{2\pi r}$$

---

## The calculation

The denominator is a single number:

$$2\pi r = 2\pi \times 0.16 = 1.00531\ \text{m}$$

So every pitch is just crossing times 75.04 divided by 1.00531, which is crossing
times 74.64:

| pattern | crossing $j_{mn}$ | prediction (Hz) | Table 4.2 (Hz) | difference |
|---|---|---|---|---|
| $(0,1)$ | 2.4048 | 179.50 | 179.5 | 0.00 |
| $(1,1)$ | 3.8317 | 286.00 | 285.4 | +0.21 % |
| $(2,1)$ | 5.1356 | 383.33 | 384.1 | −0.20 % |
| $(0,2)$ | 5.5201 | 412.03 | 412.8 | −0.19 % |
| $(3,1)$ | 6.3802 | 476.22 | 475.7 | +0.11 % |
| $(1,2)$ | 7.0156 | 523.65 | 524.1 | −0.09 % |
| $(4,1)$ | 7.5883 | 566.40 | 566.5 | −0.02 % |

---

## What just happened

Seven predictions, no fitting, maximum error a fifth of one percent.

Notice three things.

**First, the source of the differences.** The residuals are scattered around
zero rather than one-sided. If the model were systematically wrong, the errors
would lean one way. Scattered residuals mean the disagreements come from rounding
in the thesis's intermediate arithmetic, not from the physics. That is the right
diagnosis, and it is a general diagnostic skill: **look at the sign pattern of
your errors before you look at their size.**

**Second, the pitch ratios.** Divide every value by the first:

$$1.000,\ 1.593,\ 2.135,\ 2.296,\ 2.653,\ 2.918,\ 3.156$$

Compare with a string's clean $1, 2, 3, 4, 5, 6, 7$. Those are not the same kind
of list. The drum's ratios are irregular, and no amount of careful playing makes
them harmonic. This is *why* a drum does not sound like a note, and it is the
single most important thing to understand about drum acoustics.

**Third, what the model ignores.** Laird's ideal membrane assumes:

- uniform tension everywhere (a real drum is never quite even, which is why
  timpani in §7.1 show "doubled peaks" from imperfect tuning);
- perfect flexibility (real mylar has stiffness, discussed in §8.1);
- no air loading (the air inside the drum is modelled separately in chapter 5);
- small amplitude.

Capstone's agreement is therefore not evidence that Laird's full model is
accurate. It is evidence that the *ideal membrane* theory is exactly right, which
is a necessary first step before you can judge everything else.

---

## Do it yourself

Reproduce the table. The crossings are the only input you cannot easily compute
by hand, so use the script or a table.

```powershell
.\.venv\Scripts\python.exe labs\check_membrane_modes.py
```

Then answer:

**Q1.** A drum has the same skin but radius 0.32 m. Predict its first pattern's
pitch.

$\;$

**A1.** Half of 179.50, since pitch goes as $1/r$. So 89.75 Hz. A floor tom is
indeed about an octave below a rack tom of twice the size, which is the design
principle behind drum kits.

$\;$

**Q2.** A drum has the same geometry but tension doubled to 7000 N/m. Predict
$f_{01}$.

$\;$

**A2.** $c$ rises by $\sqrt{2}$, so $179.50 \times 1.414 = 253.9$ Hz. Raising
tension by 41 percent sounds like roughly one perfect fifth up. Real timpani
tuning pedals work exactly this way.

$\;$

**Q3.** Why does the $(0,2)$ pattern come in pitch between $(2,1)$ and $(3,1)$,
even though its first index is smaller than both?

$\;$

**A3.** Because the ordering is set by the *crossings*, not by $m$ or $n$
separately. $(0,2)$ uses the second crossing of order zero, $5.5201$, which
happens to lie between the first crossings of order two (5.1356) and order three
(6.3802). The labels are descriptive, not ranked. This is a small but important
lesson: in mathematics, index labels rarely encode the ordering you expect.

$\;$

**Q4.** Estimate the ratio $f_{02}/f_{01}$ from the crossings and say whether it
is a musically simple interval.

$\;$

**A4.** $5.5201/2.4048 = 2.295$. That is a little more than an octave (2.0) and
less than a twelfth (3.0). It is close to a whole tone plus an octave, which is
not a simple consonant interval. The ear hears it as a slightly sharp octave,
which contributes to the drum's characteristic hollowness.

$\;$

**Q5.** The thesis's Table 4.2 first entry reads 1179.5 in the scanned text.
Explain in one sentence why that must be wrong.

$\;$

**A5.** Because the lowest pattern of a membrane must be below all the others,
and every other entry is between 285 and 567, so a value above 1000 cannot be the
first. The stray `1` is an OCR artefact; the true value is 179.5.

---

## What this capstone does not show

It does not show that a digital waveguide mesh produces these pitches. That is a
separate and harder claim, and it is capstone C3. The gap between the two is
instructive: the ideal theory here is exact, and the mesh version of it in C3 is
accurate to a few percent because a grid cannot represent a circle exactly. The
difference between "the physics" and "the model of the physics" is the whole
subject of Part III.

---

Next: [M7. Filters and the delay bookkeeping](../M07-filters.md)