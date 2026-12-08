# math_dsp

A self-study mathematics course built around one real thesis:

> **Joel Augustus Laird**, *The Physical Modelling of Drums Using Digital
> Waveguides*, PhD dissertation, Department of Electrical and Electronic
> Engineering, University of Bristol, November 2001.
> 187 pages, CC BY-NC-ND 4.0.

The course exists because that thesis is an unusually good excuse to learn the
mathematics of sound. It starts from a vibrating string, ends with a synthesised
kettledrum, and along the way touches every idea a working audio programmer
needs: sampling, complex numbers, the wave equation, filters, spectra,
networks, and numerical methods.

You are assumed to know **high-school trigonometry and calculus**. Everything
else is built here, in order, with nothing skipped.

---

## Who this is for

Someone who wants to *understand* rather than to pass an exam. There are
questions and answers at the end of every module, but no grades, no timings, and
no exam technique. If a section feels obvious, skip it. If it feels opaque, the
lab next to it will usually settle the matter with numbers.

---

## How to read it

Every module has the same four parts.

1. **A thesis anchor.** The section and equation numbers in Laird's dissertation
   that the module unpacks, so you can always check the source.
2. **Names you will meet.** The technical vocabulary, defined once, with the plain
   word you will see for the rest of the module. The formal names never appear in
   the body again.
3. **The idea.** The main body, written in plain words.
4. **Questions and answers.** Six to nine per module, answer directly after the
   question, so you can check your understanding without hunting for a key.
5. **Numerical sanity check.** A runnable script and its actual output, so you can
   confirm the claim rather than take it on trust.

The plain-word rule is deliberate and it is the heart of this course's style.
Mathematics is full of borrowed words from other languages, and those words hide
simple ideas. So:

| The textbooks say | This course says |
|---|---|
| integral | **area** (the total piled up) |
| derivative, differentiate | **slot**, or slope (how fast one thing changes with another) |
| partial derivative | slot while holding the others still |
| eigenmode, normal mode | **pattern** (a shape the thing naturally falls into) |
| nodal line, nodal circle | **still line**, **still ring** (a place that never moves) |
| spectrum | **ingredient list** |
| Fourier transform | **recipe finder** |
| convolution | **spread and add** |
| impedance | **stubbornness** (how hard something is to push) |
| dispersion | **pitch-dependent speed** |
| transfer function | **behaviour card** |
| Nyquist frequency | **detail limit** |
| aliasing | **impostor pitch** |
| window function | **taper** |
| interpolation | **filling in between** |
| z-transform | **delay bookkeeping** |
| pole | **runaway point** |
| ansatz | **trial guess** |

Each module opens with a small box listing the formal names so you can read
other books afterwards. After that box, only the plain words are used.

---

## The shape of the course

Three parts.

**Part I, the language** (modules 1 to 3). How a continuous sound becomes a list
of numbers, and the two pieces of algebra that the rest of the course speaks:
complex numbers and series.

**Part II, the continuous physics** (modules 4 to 6). How a vibrating string,
then a membrane, obeys an equation you can derive yourself from Newton's second
law, and why a circular drum has the pitches it has.

**Part III, the discrete machinery** (modules 7 to 13). How to turn that physics
into arithmetic a computer can do at forty-four thousand steps per second:
filters, spectra, fractional delays, networks of junctions, and the numerical
error that comes with all of it.

**Part IV, judgement** (modules 14 to 16). What the simple models leave out, where
each technique stops being valid, and how to choose between modelling methods. This
part is about knowing when not to trust your own model.

Then four capstones, each a full numerical reproduction of a result from the thesis,
plus three rendered drum sounds.

```
Part I    M1 sampling     M2 complex numbers     M3 series
Part II   M4 multivar     M5 wave equation       M6 patterns
Part III  M7 filters      M8 spectra             M9 delays
          M10 networks    M11 numerics           M12 matrices   M13 impacts
          M14 stiffness   M15 rooms              M16 modal comparison
Capstones C1 pitches   C2 decay rate   C3 mesh accuracy   C4 rimguides
Audio     three rendered drum sounds
```

Read them in order. Part III leans hard on Parts I and II, and every capstone
leans on everything before it.

Full index with reading paths: [`course/index.md`](course/index.md).

---

## The PDF book

`math_dsp_course.pdf` is the whole course in one file: cover, front matter,
table of contents, glossary, modules M0–M16, and capstones C1–C4, with typeset
mathematics, all figures, bookmarks, page numbers, and working internal links.
The lab scripts, the OCR corpus, the WAV files, and the source thesis are not
part of it.

To rebuild it from the Markdown sources, create the virtualenv and install the
build dependencies:

```powershell
python -m venv .venv
.\.venv\Scripts\python.exe -m pip install reportlab pypdf Pillow
.\.venv\Scripts\python.exe pdf_build\build_pdf.py
```

The build needs pandoc and Microsoft Edge on the machine. It writes the finished
file to `math_dsp_course.pdf` and verifies the credits, figures, and bookmarks
before finishing. The cover image is `cover.png`; the front-matter credits are
kept inside the build script so they do not appear in the course text.

---

## Getting the labs running

The labs are small Python scripts that check the course's numbers. They are
optional for the reading, but they are what makes the claims trustworthy.

On Windows, from this folder:

```powershell
python -m venv .venv
.\.venv\Scripts\python.exe -m pip install -r labs\requirements.txt
.\.venv\Scripts\python.exe labs\check_membrane_modes.py
```

There is one script per capstone plus a few for individual modules. Each prints
a table and a short reading of that table. Run them in any order; they share no
state.

| Script | What it proves | Module |
|---|---|---|
| `check_sampling.py` | a fast tone can wear the disguise of a slow one | M1 |
| `check_filter_gain.py` | all-pass gain is exactly one; low-pass design hits its target | M7 |
| `check_spectrum.py` | tapers reduce smear; decay can be read from a picture | M8 |
| `check_click.py` | changing a filter's coefficient clicks, and for how long | M9 |
| `check_membrane_modes.py` | the thesis Table 4.2 pitch column | C1 |
| `check_decay.py` | the target decay rate, and why the guide length is solved for | C2 |
| `check_dispersion.py` | square grids are direction-dependent, triangular ones are not | C3 |
| `check_mesh_modes.py` | a mesh of local rules reproduces a membrane's patterns | C3 |
| `check_rimguides.py` | rimguides cut pitch error by a third, and why not more | C4 |
| `check_interface.py` | the junction rule reproduces the two-media reflection formula exactly | M10 |
| `check_loss_laws.py` | a one-knob treble drain is the square law at low frequency | M14 |
| `check_room.py` | one junction rule as drumskin and as room; the modal limit | M15 |
| `check_modal.py` | modal synthesis against a mesh, on cost and on accuracy | M16 |
| `render_audio.py` | three audible drums, and the filter-delay shift made audible | audio |
| `make_figures.py` | every figure in the course | all |

To regenerate the figures:

```powershell
.\.venv\Scripts\python.exe labs\make_figures.py
```

They are written to `course/figures/`. Each one is computed from the same
mathematics its module derives, so a figure that looks wrong is a bug rather than a
disagreement between artwork and text.

---

## The reference corpus

The thesis PDF is at `247503.pdf`, and the extracted text of all 187 pages lives in
`reference/text/` so you can search it. `reference/README.md` explains how it was
produced, how to regenerate it, and why you should treat it as a search index
rather than a source of truth.

Section numbers quoted throughout the course (`§4.1.2`, `appendix F`) refer to
that thesis.

---

## Caveats

The thesis is a scanned document and its text layer is corrupt in places. Every
equation used in this course was re-derived and checked numerically rather than
copied. Where the scan and the mathematics disagree, the mathematics wins and
the disagreement is noted in the relevant module.

Two such notes, so they do not surprise you:

- Table 4.2 in the scan reads `1179.5` for the first pitch. That is an OCR
  artefact. The correct value is `179.5` Hz, confirmed by
  `check_membrane_modes.py`.
- The scanned dispersion equations 4.1.3 and 4.1.4 are partly illegible and are
  stated in coordinates rotated to the mesh axes. Module 11 derives the
  equivalent relation from the junction rule instead, and reproduces Laird's
  conclusions.

---

## Files

```
README.md            this file
SPEC.md              the full specification: outcomes, module specs, architecture
TODO.md              build tracking, with the verification log
cover.png            supplied cover image for the PDF book
math_dsp_course.pdf  the whole course as one PDF book
pdf_build/           reproducible PDF build script, CSS, and generated files
ref_thesis.pdf       the source thesis (see reference/README.md)
course/              the modules
  index.md           the module index, with reading paths
  00-glossary.md     the normative plain-word mapping
  M00-prerequisites.md
  M01..M16-*.md
  capstones/C1..C4
  figures/*.png      generated by labs/make_figures.py
  audio/*.wav        three rendered drums, and a README
labs/                verification scripts, audio renderer, figure builder
reference/           extracted thesis text, and its caveats
```

Start with `course/00-glossary.md`, then `course/index.md`, then
`course/M00-prerequisites.md`.

---

## Licence

Copyright (c) 2026 Xyzzy Apps. All rights reserved. See [LICENSE](LICENSE).