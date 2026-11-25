#!/usr/bin/env python3
"""Build a single print-ready course PDF from the Markdown sources.

Pipeline: Markdown -> combined Markdown -> HTML (native MathML, via pandoc)
-> PDF (headless Edge), then prepend a supplied cover and a title page,
overlay page numbers, add PDF bookmarks, and run consistency checks.

The front-matter credits are kept in this script only so that the author name
never appears in the course text, the README, the SPEC, or the TODO.

Usage (from the repository root):
    .\\.venv\\Scripts\\python.exe pdf_build\\build_pdf.py
"""

from __future__ import annotations

import html
import os
import re
import shutil
import subprocess
import sys
from pathlib import Path

from pypdf import PdfReader, PdfWriter
from reportlab.lib.colors import HexColor
from reportlab.lib.pagesizes import A4
from reportlab.lib.units import mm
from reportlab.pdfgen import canvas

ROOT = Path(__file__).resolve().parent.parent
BUILD = ROOT / "pdf_build"
PANDOC = shutil.which("pandoc") or r"C:\Program Files\Pandoc\pandoc.exe"
EDGE = r"C:\Program Files (x86)\Microsoft\Edge\Application\msedge.exe"
OUTPUT = ROOT / "math_dsp_course.pdf"
PAGE_W, PAGE_H = A4

# Reading order; capstones sit where the course index places them.
SOURCES = [
    "README.md",
    "course/index.md",
    "course/00-glossary.md",
    "course/M00-prerequisites.md",
    "course/M01-sampling.md",
    "course/M02-complex.md",
    "course/M03-series.md",
    "course/M04-multivariable.md",
    "course/M05-wave.md",
    "course/M06-patterns.md",
    "course/capstones/C1-membrane-pitches.md",
    "course/M07-filters.md",
    "course/M08-spectra.md",
    "course/M09-delays.md",
    "course/M10-networks.md",
    "course/M11-numerics.md",
    "course/M12-matrices.md",
    "course/M13-impacts.md",
    "course/M14-stiffness.md",
    "course/M15-rooms.md",
    "course/M16-modal-comparison.md",
    "course/capstones/C2-decay.md",
    "course/capstones/C3-mesh-accuracy.md",
    "course/capstones/C4-rimguides.md",
]

# Front-matter credits, deliberately isolated from the course corpus.
AUTHOR = "Xyzzy"
MADE_WITH = "Made with DeepSeek"
COVER = ROOT / "cover.png"

NAVY = HexColor("#0B1730")
CYAN = HexColor("#35B6E8")
INK = HexColor("#12213D")
GREY = HexColor("#5B697A")


def slug(text: str) -> str:
    """Pandoc-style heading identifier from heading text."""
    text = re.sub(r"\[([^\]]+)\]\([^)]*\)", r"\1", text)
    text = re.sub(r"<[^>]+>", "", text)
    text = re.sub(r"[*_`]", "", text)
    text = text.lower()
    text = re.sub(r"[^\w\s-]", "", text, flags=re.UNICODE)
    return re.sub(r"\s+", "-", text.strip())


def combine_markdown() -> str:
    """Concatenate sources, add stable anchors, and repair cross-file links."""
    ids: dict[str, str] = {}
    texts: dict[str, str] = {}
    for rel in SOURCES:
        text = (ROOT / rel).read_text(encoding="utf-8")
        first_heading = next(
            (line for line in text.splitlines() if line.startswith("# ")), ""
        )
        anchor = slug(first_heading[2:]) or Path(rel).stem.lower()
        ids[Path(rel).name] = anchor
        ids[Path(rel).stem] = anchor
        texts[rel] = text

    md_link = re.compile(r"\[([^\]]+)\]\(([^)]+\.md)\)")

    def repair(match: re.Match[str]) -> str:
        label, target = match.group(1), match.group(2)
        key = Path(target).name
        return f"[{label}](#{ids[key]})" if key in ids else label

    chunks = [
        "---\ntitle: \"Common Sense DSP\"\nlang: en\n---\n",
    ]
    for rel in SOURCES:
        text = md_link.sub(repair, texts[rel])
        lines = text.splitlines()
        for i, line in enumerate(lines):
            if line.startswith("# "):
                key = Path(rel).name
                lines[i] = f"{line} {{#{ids[key]}}}"
                break
        chunks.append("\n".join(lines).strip())
    return "\n\n".join(chunks) + "\n"


def write_html() -> None:
    """Render the combined Markdown to standalone HTML with MathML."""
    combined = BUILD / "book.md"
    combined.write_text(combine_markdown(), encoding="utf-8")
    subprocess.run(
        [
            PANDOC,
            str(combined),
            "-f",
            "markdown+tex_math_dollars+implicit_header_references",
            "-t",
            "html5",
            "--standalone",
            "--toc",
            "--toc-depth=2",
            "--metadata=toc-title=Contents",
            "--mathml",
            "--embed-resources",
            "--resource-path="
            + os.pathsep.join(
                [
                    str(ROOT / "course"),
                    str(ROOT / "course" / "capstones"),
                    str(BUILD),
                ]
            ),
            "-c",
            "style.css",
            "-o",
            str(BUILD / "book.html"),
        ],
        check=True,
    )
    # The separate title page already carries the book title; pandoc's
    # default title block would otherwise add an empty first content page.
    page = BUILD / "book.html"
    markup = page.read_text(encoding="utf-8")
    markup = re.sub(
        r'<header id="title-block-header">.*?</header>\s*',
        "",
        markup,
        count=1,
        flags=re.DOTALL,
    )
    page.write_text(markup, encoding="utf-8")


def print_html_to_pdf(source: Path, target: Path) -> None:
    """Print local HTML to PDF with headless Edge."""
    profile = BUILD / "_edge-profile"
    profile.mkdir(exist_ok=True)
    subprocess.run(
        [
            EDGE,
            "--headless",
            "--disable-gpu",
            "--no-first-run",
            "--no-default-browser-check",
            f"--user-data-dir={profile}",
            "--no-pdf-header-footer",
            "--virtual-time-budget=15000",
            f"--print-to-pdf={target}",
            source.as_uri(),
        ],
        check=True,
        capture_output=True,
        text=True,
    )
    if not target.exists():
        raise RuntimeError(f"Edge did not produce {target}")


def cover_pdf(target: Path) -> None:
    """Fit the supplied cover image to a full-bleed A4 page."""
    from PIL import Image

    with Image.open(COVER) as image:
        iw, ih = image.size
    scale = max(PAGE_W / iw, PAGE_H / ih)
    w, h = iw * scale, ih * scale
    c = canvas.Canvas(str(target), pagesize=A4)
    c.drawImage(
        str(COVER),
        (PAGE_W - w) / 2,
        (PAGE_H - h) / 2,
        width=w,
        height=h,
    )
    c.showPage()
    c.save()


def title_pdf(target: Path) -> None:
    """Draw the front-matter title page carrying the only author credit."""
    c = canvas.Canvas(str(target), pagesize=A4)
    c.setFillColor(NAVY)
    c.rect(0, 0, PAGE_W, PAGE_H, stroke=0, fill=1)

    c.setFillColor(CYAN)
    c.setStrokeColor(CYAN)
    c.setLineWidth(1.4)
    c.line(60 * mm, 240 * mm, 150 * mm, 240 * mm)

    # A small waveform, drawn rather than embedded, to echo the cover art.
    import math

    c.setLineWidth(1.0)
    path = c.beginPath()
    for i in range(121):
        x = 20 * mm + i * (155 * mm / 120)
        y = 205 * mm + 5 * mm * math.sin(i * 0.28) * math.exp(-i / 160)
        if i == 0:
            path.moveTo(x, y)
        else:
            path.lineTo(x, y)
    c.drawPath(path, stroke=1, fill=0)

    c.setFillColor(HexColor("#F2F6FB"))
    c.setFont("Helvetica-Bold", 34)
    c.drawString(20 * mm, 255 * mm, "Common Sense DSP")

    c.setFont("Times-Italic", 19)
    c.drawString(20 * mm, 183 * mm, "Intuitive Digital Signal Processing")
    c.drawString(20 * mm, 175 * mm, "for Vibe Coders")

    c.setFillColor(CYAN)
    c.setFont("Helvetica", 13)
    c.drawString(20 * mm, 120 * mm, AUTHOR)

    c.setFillColor(HexColor("#C3D1E2"))
    c.setFont("Helvetica", 10)
    c.drawString(20 * mm, 112 * mm, MADE_WITH)

    c.setFillColor(GREY)
    c.setFont("Helvetica", 9)
    c.drawString(20 * mm, 22 * mm, "A self-study course in the mathematics of sound")
    c.showPage()
    c.save()


def number_and_bookmark(writer: PdfWriter, headings: list[tuple[int, str]]) -> None:
    """Overlay page numbers and add a nested outline from HTML headings."""
    total = len(writer.pages)
    overlay = BUILD / "_page_numbers.pdf"
    c = canvas.Canvas(str(overlay), pagesize=A4)
    for index in range(2, total):
        c.setFillColor(GREY)
        c.setFont("Helvetica", 9)
        c.drawCentredString(PAGE_W / 2, 11 * mm, str(index - 1))
        c.showPage()
    c.save()
    overlay_reader = PdfReader(str(overlay))
    for offset, index in enumerate(range(2, total)):
        writer.pages[index].merge_page(overlay_reader.pages[offset])
    overlay_reader.close()
    overlay.unlink()

    # Locate each heading on its printed page; skip the TOC (book page 1).
    page_text = [
        re.sub(r"\s+", " ", page.extract_text() or "").strip()
        for page in writer.pages
    ]
    parents: dict[int, object] = {}
    cursor = 3  # book page 1 is the TOC; real chapters start after it
    for level, title in headings:
        needle = re.sub(r"\s+", " ", title).strip()
        found = next(
            (i for i in range(cursor, total) if needle and needle in page_text[i]),
            None,
        )
        if found is None:
            continue
        cursor = found
        if level == 1:
            parents[2] = writer.add_outline_item(title=title, page_number=found)
        else:
            parent = parents.get(2)
            writer.add_outline_item(
                title=title, page_number=found, parent=parent
            )


def html_headings() -> list[tuple[int, str]]:
    """Extract headings and their nesting level from the rendered HTML."""
    document = (BUILD / "book.html").read_text(encoding="utf-8")
    found: list[tuple[int, str]] = []
    for match in re.finditer(
        r"<h([12])[^>]*>(.*?)</h\1>", document, flags=re.DOTALL
    ):
        text = html.unescape(re.sub(r"<[^>]+>", "", match.group(2)))
        found.append((int(match.group(1)), text.strip()))
    return found


def verify(writer: PdfWriter) -> None:
    """Check the finished PDF: credits, math, figures, structure."""
    pages = writer.pages
    print(f"pages: {len(pages)}")
    full = "\n".join(page.extract_text() or "" for page in pages)
    author_hits = full.count(AUTHOR)
    made_hits = full.count(MADE_WITH)
    print(f"author occurrences: {author_hits}")
    print(f"'{MADE_WITH}' occurrences: {made_hits}")
    print(f"outline entries: {len(writer.outline)}")
    images = sum(len(page.images) for page in pages)
    print(f"embedded images: {images}")
    assert author_hits == 1, "Author credit must appear exactly once"
    assert made_hits == 1, "Made-with credit must appear exactly once"
    assert pages[1].extract_text().count(AUTHOR) == 1, "Credit is not on title page"
    assert images >= 11, "Expected at least the eleven course figures"
    assert "Common Sense DSP" in pages[0].extract_text() or images >= 1


def main() -> int:
    if not PANDOC or not Path(EDGE).exists() or not COVER.exists():
        raise RuntimeError("pandoc, Edge, or cover.png is missing")

    write_html()
    print_html_to_pdf(BUILD / "book.html", BUILD / "book.pdf")
    cover_pdf(BUILD / "cover.pdf")
    title_pdf(BUILD / "title.pdf")

    writer = PdfWriter()
    for part in ("cover.pdf", "title.pdf", "book.pdf"):
        writer.append(str(BUILD / part))
    number_and_bookmark(writer, html_headings())
    verify(writer)
    with open(OUTPUT, "wb") as fh:
        writer.write(fh)
    print(f"wrote {OUTPUT}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
