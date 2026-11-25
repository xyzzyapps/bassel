"""One-off helper: extract text from the thesis PDF for course reference.

Reads 247503.pdf and writes plain-text pages to reference/text/page_XXX.txt plus a
single concatenated reference/text/full.txt. Kept out of the course proper; the
output is a search index, not a source of truth. See reference/README.md.
"""

import pathlib
import sys

from pypdf import PdfReader


def main() -> None:
    """Extract every page of the thesis into reference/text/ as UTF-8."""
    root = pathlib.Path(__file__).parent
    pdf_path = root / "247503.pdf"
    out_dir = root / "reference" / "text"
    out_dir.mkdir(parents=True, exist_ok=True)

    reader = PdfReader(str(pdf_path))
    print(f"pages: {len(reader.pages)}")

    chunks = []
    for index, page in enumerate(reader.pages, start=1):
        try:
            text = page.extract_text() or ""
        except Exception as exc:  # noqa: BLE001 - report and continue
            text = f"<<EXTRACTION FAILED: {exc}>>"
        (out_dir / f"page_{index:04d}.txt").write_text(text, encoding="utf-8")
        chunks.append(f"\n===== PAGE {index} =====\n{text}")

    (out_dir / "full.txt").write_text("".join(chunks), encoding="utf-8")
    print("done")


if __name__ == "__main__":
    sys.exit(main())