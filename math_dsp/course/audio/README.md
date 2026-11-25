# The audio files

Three rendered drum sounds, produced by `labs/render_audio.py`, in `course/audio/`.

They exist because everything else in this course is numbers, and at some point the numbers
should make a noise.

| file | what it is | what it demonstrates |
|---|---|---|
| `drum-hit.wav` | circular mesh struck off-centre, damped | capstone C3 plus module 7's damping |
| `drum-centre.wav` | the same mesh struck at the centre | module 6's strike selectivity |
| `drum-tight.wav` | the same mesh at 1.4 times the tension | module 5, pitch rising as the square root of tension |

All are mono, 16-bit, 22,050 Hz, four seconds.

---

## What to listen for

**In `drum-hit.wav`:** the attack is bright and the body is duller. That ordering is the
treble drain doing its job — high partials fade in milliseconds, low ones ring for a second.
Module 14 explains why that is what makes a struck object sound struck.

**Comparing `drum-hit.wav` with `drum-centre.wav`:** the centre strike is rounder and
duller. That is not an artefact. A centre strike cannot excite patterns whose still lines
pass through the centre, and those patterns carry much of the brightness. Every drummer
knows this by feel; module 6 explains it by geometry.

**Comparing `drum-hit.wav` with `drum-tight.wav`:** the tight one is clearly higher. Module
5 says pitch rises with the square root of tension, so 1.4 times the tension gives about
1.18 times the pitch. The render measures 217 Hz to 274 Hz, a ratio of 1.26, which is close
to the predicted 1.18 with the residual explained below.

---

## The honest caveat

The renders are about **twenty percent flat** compared with the geometry prediction. This
is not hidden, and it is not a mystery.

`render_audio.py` reports two pitch measurements for each file: one barely damped, one
properly damped.

```
   predicted fundamental       271.3 Hz
   measured, barely damped     269.0 Hz
   measured, damped            217.5 Hz
```

Barely damped, the mesh lands within one percent of the prediction. Properly damped, it
drops a fifth.

**The cause is the trap from module 7 and capstone C2.** The treble drain sits inside the
mesh's loop. A filter inside a loop delays, and a delay lowers the pitch unless the loop is
shortened to compensate. Capstone C2 fixes this with Laird's equation 4.1.24; the render
leaves it visible instead, because hearing the effect is more instructive than having it
quietly corrected.

The fix, if you want it: shorten the effective radius to compensate for the drain's delay,
exactly as C2 does for guide length. It is left as an exercise and is noted in the TODO.

---

## Regenerating them

```powershell
.\.venv\Scripts\python.exe labs\render_audio.py
```

The script is deterministic: no randomness, no external samples. The same command produces
byte-identical files, which is why they are safe to commit.

---

## Why the files are in the repository

Ten megabytes of PNG figures are already committed, so a few hundred kilobytes of audio is
not a new kind of decision. The alternative — asking the reader to run a script before they
can hear anything — puts a barrier in front of the one part of this course that is
genuinely immediate.

If you would rather they were generated on demand, delete them and add
`course/audio/` to `.gitignore`. Nothing in the course depends on their presence; only this
page does.