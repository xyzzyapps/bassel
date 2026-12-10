# bassel

A CLAP instrument that models a bass drum / timpani head with Bessel functions
and draws the vibrating membrane in 3D while it rings.

The physics is real: each mode's frequency is a ratio of Bessel zeros
(`J_n(j_nm r)`), a strike at the centre excites only the axially symmetric modes,
and a strike near the rim brings in the angular ones. The editor shows the actual
superposition, not a canned animation, and a mallet sits at the strike point you
choose.

A circular membrane covers a surprising range of percussion once it is allowed to
be **loaded** with a heavier patch. That one property separates an unpitched drum
from a pitched one, and it is why tabla, mridangam, dholak, timpani and a plain
bass drum can all be the same synth. Thirteen instruments ship as presets; they are
parameter bundles derived from the physics, not samples.

![bassel editor](docs/tab_membrane.png)

There is a second tab that plots the Bessel functions themselves:

![Bessel tab](docs/tab_bessel.png)

## Requirements

- Windows 10 or later, x64
- A CLAP host (REAPER, Bitwig, Tracktion, Kushview Element, ...)
- To build: MinGW-w64 UCRT (MSYS2 `ucrt64`), CMake 3.21+, Ninja

Nothing else is needed at build time: the CLAP SDK, raylib and GLFW are vendored
in `third_party/`. The GUI uses **JetBrains Mono**, which is compiled into the
binary; no font file is needed at runtime.

## Build

```powershell
cmake -S . -B build -G Ninja `
  -DCMAKE_CXX_COMPILER="C:/msys64/ucrt64/bin/g++.exe"
cmake --build build
```

Artefacts land in `build/`:

| file | what it is |
|---|---|
| `bassel.clap` | the plugin |
| `bassel_standalone.exe` | the same instrument in its own window, with audio |
| `bassel_host.exe` | headless CLAP loader used for testing |
| `render_wav.exe` | offline one-note renderer |
| `test_*.exe` | unit tests |

Run the tests:

```powershell
ctest --test-dir build --output-on-failure
```

## Editing the source (literate program)

`bassel.md` is the source of truth: a
[goweb](https://github.com/xyzzyapps/goweb) literate program that tangles to the
committed `.cpp`, `.hpp`, `CMakeLists.txt` and tooling. The normal build above
uses those committed files and does not need Go or goweb.

goweb is intentionally not committed. Build it once into `tools/goweb.exe`:

```powershell
git clone --depth 1 https://github.com/xyzzyapps/goweb third_party/goweb
Push-Location third_party/goweb
go build -o ../../tools/goweb.exe ./cmd/goweb
Pop-Location
```

Then edit `bassel.md` and tangle with the CLI:

```console
.\tools\goweb.exe tangle bassel.md   # rewrites the C++ source tree
git diff                             # review the document + generated sources
```

Tangle is idempotent: running it again with no edits must leave `git diff`
unchanged. That is the drift check between `bassel.md` and the committed tree.

The rendered literate document is published at
[docs/bassel.html](docs/bassel.html). Regenerate it with:

```console
.\tools\goweb.exe render bassel.md -o docs\bassel.html
```

Every tangled file is stored with LF line endings and exactly one trailing
newline, which is what goweb emits. `src/core/synth.cpp` writes its xorshift
shifts as multiply/divide because a literal double-angle token in a chunk is
parsed as a chunk reference.

## Install

Copy `bassel.clap` into your host's CLAP search path, or use your host's
"add plugin folder" feature and point it at the build directory. The plugin is
self-contained: it has no runtime dependencies beyond the Windows system DLLs.

## Playing

Open the plugin's editor. It is playable with a mouse and a computer keyboard:

| input | action |
|---|---|
| click or drag on the piano | play notes; drag across keys to glissando |
| `A W S E D F T G Y H U J K` | chromatic keyboard starting at C3 |
| `O L P` | continue upward |
| `Z` / `X` | transpose the keyboard down / up an octave |
| `space` | choke the head |
| left-drag on the surface | orbit the camera |
| shift + left-drag | pan |
| mouse wheel | zoom |
| click a tab | switch to the live mode-shape view |

MIDI notes retune the head before striking, so it plays melodies as well as
single hits.

The head is **flat at rest** and only warps while it is sounding. The mallet's
position is controlled by the **Strike**, **Stick Angle**, **Stick Height** and
**Stick Tilt** parameters; the first two also change which partials you hear,
because hitting nearer the rim brings out the angular modes.

## The standalone

The standalone is the quickest way to hear it and to iterate on the visuals. It
runs the identical synth and GUI, and opens the default audio device.

```powershell
.\build\bassel_standalone.exe
```

Useful flags:

```powershell
.\build\bassel_standalone.exe --tune 82.41     # start tuned to E2
.\build\bassel_standalone.exe --no-audio       # visual work, no device
.\build\bassel_standalone.exe --tab 1          # open on the Bessel tab
.\build\bassel_standalone.exe --set stick_azimuth=200 --set stick_tilt=40
.\build\bassel_standalone.exe --shot out.png --frames 60   # headless screenshot
```

## Offline rendering

```powershell
.\build\render_wav.exe -o drum.wav -n 36 -d 3 -v 0.9
```

`-n` is a MIDI note; `-t` tunes in Hz instead. It prints peak and RMS so a
silent or clipping render is obvious.

## Controls

| control | effect |
|---|---|
| **Tune** | fundamental, 30–400 Hz; shown as a note name |
| **Decay** | how long the fundamental rings, 0.05–12 s |
| **Damping** | how much faster the higher partials die |
| **Beater** | amount of stick noise in the attack |
| **Pitch Drop** | the sharp attack bend that makes it sound struck |
| **Strike** | where the head is hit; centre is pure boom, rim is bright |
| **Stick Angle** | where around the head the mallet sits, in degrees |
| **Stick Height** | how high the mallet is held above the skin |
| **Stick Tilt** | how far the mallet leans, 0-85 degrees |
| **Syahi Size** | radius of the loaded patch — **this decides the instrument** |
| **Syahi Mass** | how much heavier the patch is than the skin |
| **Gain** | output level |
| **Wires** | snare-wire rattle, gated by the head's own vibration |
| **H2 Pitch** | tuning of the second (resonant) head, in semitones from the first |
| **Coupling** | how much the two heads exchange energy; zero keeps the second head silent |
| **Kettle** | air-spring coupling to a kettle cavity; the timpani character |
| **Body** | vessel/shell resonator bank; the pot clang of a ghatam |
| **Stick 2** | strength of a second beater, 0 = one stick |
| **Stick 2 Pos** | where the second beater lands, centre to rim |
| **Stick 2 Angle** | angle of the second beater around the head |
| **Stick 2 Vel** | velocity of the second beater relative to the first |
| **Pressure** | palm pressure after the strike; a decaying downward pitch bend |
| **Patch Offset** | moves the syahi off centre; the bayan's asymmetric modes |
| **H2 Syahi** | loading radius of the second head |
| **H2 Mass** | loading density of the second head |
| **Bowl** | size of the kettle cavity; scales its Helmholtz resonance |

`Stick Height` and `Stick Tilt` are visual only — they move the drawn mallet and
provably do not touch the audio. `Stick Angle` moves the mallet *and* rotates
which lobes light up on the surface.

## Loaded heads: one membrane, many drums

An unloaded membrane's partials are 1 : 1.59 : 2.14 — inharmonic, so it has no
pitch. That's a timpani or a bass drum, and it's correct.

A tabla gets a definite pitch by gluing a heavier patch (*syahi*) to the head.
Raman showed in 1934 that the right loading collapses the low modes onto a
harmonic ladder. bassel models that: **Syahi Size** and **Syahi Mass** change the
boundary-value problem, and the partials follow.

| preset | what the loading does |
|---|---|
| Tabla Dayan | 60x patch, partials near 1 : 2 : 3 : 4 — a clear octave |
| Tabla Bayan | 22x, larger, deep and gliding |
| Mridangam | 40x, heavy shell, long sustain |
| Ghatam | 12x, small bright patch, clay-pot ring |
| Dholak / Dhol / Thavil | lighter patches, more skin slap than pitch |
| Kanjira / Timpani / Bass Drum / Snare / Frame Drum | no patch, inharmonic |
| Two-Headed Drum | no patch; two coupled heads tuned a fifth apart |

Each preset carries a note on its acoustics. Pick one and drag the size or mass to
interpolate between instruments — the physics stays valid in between, it doesn't
snap between samples.

## The Bessel tab

The second tab plots every mode of the head live, across its radius. Strike a
note and the curves rise as the partials ring and shrink as they decay. Colours
group modes that share a shape around the rim, so the legend tells you which
family you are looking at.

This is the tab that explains the sound: each curve's zeros are its nodal circles,
and its colour family is its number of nodal diameters. That is why a drum is
inharmonic — the partials are set by where these curves cross zero, not by whole
number multiples.

## How it works, briefly

A circular membrane clamped at the rim has normal modes

```
J_n(j_nm r) * cos(n * phi)
```

where `j_nm` is the m-th zero of the Bessel function `J_n`. Since
`f_nm = f_01 * j_nm / j_01`, the mode frequencies are fixed by the zeros, which
is why a drum sounds inharmonic. bassel runs 24 of these modes as complex
decaying phasors, sets each one's initial amplitude from where the head was
struck, and sums them.

The renderer evaluates the same sum over a 65x33 grid each frame and draws it
with a diverging blue-white-pink colormap and a black wireframe.

For the full architecture, the numerics, the threading model and the test plan,
see [bassel.md](bassel.md).

Known shortcomings — including two real-time safety bugs that can cause dropouts —
are catalogued with measurements in [LIMITATIONS.md](LIMITATIONS.md). Read that
before relying on this live.

## Project layout

```
bassel.md      literate source of truth; `tools/goweb.exe tangle bassel.md` writes the tree
src/core/      Bessel maths, loaded-membrane solver, presets, synth  (no OS, no GL)
src/gui/       raylib renderer, live plot, widgets, Win32 host, embedded font
src/plugin/    CLAP entry, ports, params, state, GUI wiring           (no raylib)
src/platform/  generated GLFW IAT shim
tools/         standalone, headless host, WAV renderer, font embedder
tests/         unit tests
third_party/   CLAP 1.2.10, raylib 5.5, GLFW, JetBrains Mono (OFL)
docs/          probe notes, screenshots, rendered bassel.html
```

## Licence notes

bassel is licensed under the Mozilla Public License 2.0; see
[LICENSE.md](LICENSE.md). The `math_dsp/` course is not under the MPL; it
carries its own plain copyright notice in [math_dsp/LICENSE](math_dsp/LICENSE).

Vendored code keeps its own licence: CLAP is MIT, raylib is zlib, GLFW is zlib.
JetBrains Mono is under the SIL Open Font License 1.1; see
`third_party/fonts/OFL.txt`.
