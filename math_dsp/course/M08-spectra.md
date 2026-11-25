# M8. The ingredient list

**Thesis anchor:** appendix B.5 (discrete transforms); §4.1.4 and chapter 7 (the
analysis method, waterfall plots, Hanning taper, 50 percent overlap).

## Names you will meet

- **Fourier series**: writing a repeating shape as a sum of sines and cosines.
- **Discrete-time Fourier transform**: the ingredient list of an infinite
  sequence.
- **Discrete Fourier transform**, DFT: the ingredient list of a finite block.
- **Inverse transform**: rebuilding the wobble from the list.
- **Fast Fourier transform**, FFT: a shortcut for computing the DFT quickly.
- **Window**: a taper applied to a block before analysis.
- **Spectrogram / waterfall**: a picture of the ingredient list over time.
- **Power spectrum**: the list of squared magnitudes.

Plain words after this box: **ingredient list**, **recipe finder**, **taper**,
**pitch-over-time picture**.

---

## The idea

### Every wobble is a pile of pure tones

This is the central fact of the subject, and it is worth stating in the strongest
form: **any repeating wobble at all can be built by adding up pure sine waves at
whole-number multiples of a base pitch.** One sine for the base, one for twice,
one for three times, and so on, each with its own loudness.

Laird's thesis runs on this. A drum's sound is a pile of pure tones (its
patterns, from M6). To check a model against reality, you compare the piles. The
tool that separates a pile into its members is the **recipe finder**, and its
output is the **ingredient list**.

The reason it works is M2's spinning arrow. A pure tone is $A e^{j\omega n}$: an
arrow with length $A$ spinning at rate $\omega$. To find out how much of rate
$\omega$ is present in a signal, you compare the signal against an arrow spinning
at that rate. If they agree, they reinforce; if not, they cancel. That comparison
is one multiplication and one sum.

### The comparison, written out

For a finite list of $N$ samples $x[n]$, the ingredient list is

$$X[k] = \sum_{n=0}^{N-1} x[n]\, e^{-j 2\pi k n/N}$$

Laird writes the same thing with an index shift in appendix B.5, equation B.1:

$$X(k) = \sum_{n=1}^{N} x(n)\exp\!\left[\frac{-j2\pi(k-1)(n-1)}{N}\right]$$

Read it structurally:

- Walk along the signal, one sample at a time.
- At each sample, multiply by an arrow spinning at rate $k$ cycles per block.
- Add up all those products.

If the signal contains rate $k$, the products line up and the sum is large. If
it does not, they point in all directions and the sum is near zero. That is the
whole mechanism: **agreement adds, disagreement cancels.**

### The funny zero at the start of the list

A real signal has no "minus one" frequency, so its ingredient list comes out
symmetric: entry $k$ and entry $N-k$ are mirror images. People usually read only
the first half, because the second half carries no new information. That is why
the detail limit of M1 appears here too: the first half of the list covers zero to
half the sample rate, and that is all the distinct information there is.

### Rebuilding

The inverse transform is the same operation with the arrows spinning the other
way, divided by the count:

$$x[n] = \frac{1}{N}\sum_{k=0}^{N-1} X[k]\,e^{+j2\pi k n/N}$$

his equation B.2. So the round trip loses nothing. Nothing is approximated; the
list and the wobble are the same information in two costumes.

That is worth pausing on. Chopping a signal into an ingredient list is not
lossy, in principle. The losses come from how you *cut the block*, which is the
next section.

### The problem with cutting

You cannot analyse an infinite signal, so you take a block: say 1024 samples.
That means you have implicitly said "the signal repeats every 1024 samples", which
it does not.

Where the block starts and stops, the signal usually jumps from something to
something else. That jump is not in the original sound; you created it. And a
jump, as M1 explains, is made of very high frequencies. So your ingredient list
now contains high-frequency rubbish that is entirely your own doing.

This is called **leakage**, and it is the single most common cause of confusing
spectra. You look at a picture, see energy at 800 Hz, and the sound has nothing at
800 Hz.

### The cure: taper

Multiply the block by a smooth hump that is zero at both ends before analysing.
Then there is no jump, because the block already fades to nothing at its edges.

That hump is a **taper**. The commonest is the Hanning taper:

$$w[n] = \frac{1}{2}\left(1 - \cos\frac{2\pi n}{N-1}\right)$$

which rises smoothly from zero at the start, to one in the middle, back to zero.
Laird uses exactly this: "performing a Fourier analysis of 2048 points with Hanning
window and 50% overlap."

Why 50 percent overlap? Because the taper throws away information at its edges: it
multiplies by nearly zero there, so those samples hardly contribute. If you only
analyse non-overlapping blocks, the edge samples are effectively lost. By
analysing blocks that overlap by half, every sample gets a fair hearing in at
least one block's middle.

The cost is real: you do twice as many analyses. The benefit is a clean
pitch-over-time picture. The lab measures the improvement and finds roughly 34 dB
less smear.

![Taper, leakage, and decay](figures/m8-taper.png)

*Left: the taper is a smooth hump that reaches zero at both ends. Middle: the
ingredient list around a tone that does not fit its block. Without a taper (red)
the energy smears far to either side; with one (blue) the skirt collapses by
about 34 dB. Right: a decaying tone plotted on a decibel scale is a straight
line, and its slope is the decay rate.*

### The trade-off you cannot avoid

Tapering is not free. A wide block gives fine frequency resolution but coarse
time resolution; a narrow block gives the reverse. This is not a limitation of any
particular method; it is fundamental. You cannot know exactly when something
happened and exactly what pitch it was, to unlimited precision, at the same time.

The practical rule: **choose the block length to match the feature you care
about.** Laird wants to watch a mode's *level* over time and does not need
fine detail in pitch, so 2048 samples (about 93 ms at 22 kHz) is a sensible
compromise: it resolves pitches about 11 Hz apart, which is plenty for a drum
whose patterns are tens of Hz apart.

### The pitch-over-time picture, and reading decay from it

Do the analysis on a sliding block: analyse samples 0 to 2047, then 1024 to 3071,
then 2048 to 4095, and so on. Stack the results side by side and you have a
picture with time across and pitch up, with brightness showing loudness.

Laird calls this a waterfall plot (§4.1.4) and uses it to demonstrate three
things at once:

- which patterns are present;
- that high patterns fade before low ones, showing the treble drain works;
- the actual decay rate, which he reads off and compares with the design target.

**Reading a decay rate.** Pick one pattern. Follow its brightness down the page. If
it starts at 0 dB and reaches $-30$ dB after one second, the decay is
$-30$ dB/s. That is the measurement, and it is how Laird verifies his equation
4.1.19 arithmetic.

In numbers: amplitude falls as $10^{-t/\tau}$ for some time constant $\tau$, so on
a decibel plot it is a straight line, and the slope *is* the decay rate. Fitting a
straight line to the log of the brightness is exactly what the lab does, and it
recovers $-30.00$ dB/s from a signal built with $-30$ dB/s.

### What the ingredient list cannot tell you

Three honest limitations, worth knowing before you trust a picture.

**Phase is invisible.** The ingredient list has a phase for every entry, but
almost all plots show only the size. Two sounds with identical size lists and
different phases sound different (this is why a transient and a steady tone can
have the same spectrum) but look the same on a magnitude plot.

**It assumes things that are not true.** The listing assumes the signal repeats at
the block boundary. If it does not, the list is an approximation, which is why the
taper exists.

**It cannot distinguish a genuine tone from a ringing artefact.** A sharp transient
produces broad energy across many entries, which looks a lot like a broad
resonance. Telling them apart needs the pitch-over-time picture: a resonance stays
at its pitch while fading; a transient's energy is everywhere and fades quickly.
Laird runs into exactly this in §4.1.4, noting "a faint high frequency ring
throughout the sample" and wondering whether it was a coding mistake.

---

## Questions and answers

**Q1.** A block of 1024 samples at 22,050 Hz. What is the spacing between
ingredient list entries?

$\;$

**A1.** $22050/1024 = 21.5$ Hz. And it covers 0 to 11,025 Hz in 512 usable
entries. So a drum with patterns 20 Hz apart needs a longer block than this to
separate them.

$\;$

**Q2.** Why does a pure tone at exactly 500 Hz in a 1,000 Hz-sampled, 100-sample
block show up as a single entry, while a tone at 505 Hz smears?

$\;$

**A2.** Because 500 Hz completes exactly 50 cycles in the block, so it fits whole
and needs only one entry (entry 50). 505 Hz completes 50.5 cycles, so it does not
fit, and the mismatch at the block boundary spreads its energy across neighbouring
entries.

$\;$

**Q3.** Explain in one sentence why a taper reduces smear.

$\;$

**A3.** Because smear is caused by the abrupt jump at the block's edges, and a
taper removes the jump by fading the signal to zero before the edge arrives.

$\;$

**Q4.** Why does Laird use 50 percent overlap rather than 0 percent?

$\;$

**A4.** Because the taper suppresses the block's edges, so those samples barely
contribute to their own block. With half-overlap, every sample sits near the
middle of some block and therefore contributes fully somewhere. Without overlap,
you would effectively throw away half your signal.

$\;$

**Q5.** A waterfall plot shows one pattern fading from 0 dB to $-27$ dB in 0.9
seconds. What is the decay rate in dB/s?

$\;$

**A5.** $-27/0.9 = -30$ dB/s. Which is precisely the target in capstone C2, and
shows why that number is chosen: it is a realistic rate for a drum's fundamental
to fade over roughly a second.

$\;$

**Q6.** Why does doubling the block length halve the frequency spacing but
double the time smearing?

$\;$

**A6.** Frequency spacing is sample rate divided by block length, so doubling the
block halves the spacing. But a longer block is a longer window in time, so it
averages over a longer stretch and cannot say precisely when something changed.
The two resolutions trade off directly, and no method escapes it.

$\;$

**Q7.** You see strong energy at 800 Hz in a spectrum of a drum whose highest
pattern is 567 Hz. What are the two most likely explanations?

$\;$

**A7.** Either leakage from a badly cut block (cured by tapering), or an actual
sharp transient (the strike itself) which genuinely contains energy at all
frequencies. To distinguish: look at the pitch-over-time picture. A transient's
800 Hz energy will be a brief flash at the strike; leakage will be a steady haze
across the whole analysis.

$\;$

**Q8.** Why is the second half of a real signal's ingredient list redundant?

$\;$

**A8.** Because a real signal has no separate "negative frequency" content, so
entry $k$ and entry $N-k$ must be mirror images. Only $N/2$ distinct values exist,
which is M1's detail limit reappearing: half the sample rate is all the distinct
information a sample rate can carry.

---

## Numerical sanity check

`labs/check_spectrum.py` verifies both halves of this module.

Part 1 measures leakage for a tone that does not fit its block:

```
1. A tone that does NOT fit the block exactly
   leak without taper:   -8.1 dB above the tone
   leak with taper:     -41.9 dB above the tone
```

That is a 34 dB improvement in the amount of rubbish sitting outside the tone.
The taper costs a slightly wider peak and buys a far cleaner floor, which is
exactly the trade described above.

Part 2 reads a decay rate from a pitch-over-time picture:

```
2. Read a decay rate from a pitch-over-time picture
   designed decay  -30.00 dB/s
   measured decay  -30.00 dB/s
   error           -0.00 %
```

Zero percent error on the measurement method. That matters because the whole of
Laird's chapter 7 rests on being able to read decay rates off these plots. If the
reading method were biased, his conclusions would be too.

You can also confirm the symmetry claim of Q8:

```powershell
.\.venv\Scripts\python.exe -c "import numpy as np; x=np.random.randn(8); X=np.fft.rfft(x); Y=np.fft.fft(x); print(np.round(np.abs(Y),4)); print('mirror:', np.allclose(np.abs(Y[1:8]), np.abs(Y[7:0:-1])))"
```

The full transform is symmetric about its midpoint, which is why only half is
ever plotted.

---

Next: [M9. Filling in between](M09-delays.md)