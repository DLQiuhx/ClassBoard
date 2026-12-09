#!/usr/bin/env python3
"""Build the single-file dist/ClassBoard.html from src/ClassBoard.src.html + PDF.js assets.

Usage:
    1. 把 PDF.js 的 pdf.min.js 与 pdf.worker.min.js 放到 pdfjs/ 目录
    2. python3 tools/build_classboard.py
"""
import base64
import pathlib

root = pathlib.Path(__file__).resolve().parent.parent
src_path = root / "src" / "ClassBoard.src.html"
pdf_dir = root / "pdfjs"
out_path = root / "dist" / "ClassBoard.html"

src = src_path.read_text(encoding="utf-8")
pdf = (pdf_dir / "pdf.min.js").read_text(encoding="utf-8")
worker = base64.b64encode((pdf_dir / "pdf.worker.min.js").read_bytes()).decode("ascii")

marker = '<script src="pdfjs/pdf.min.js"></script>'
if marker not in src:
    raise SystemExit("pdfjs script tag not found")
src = src.replace(marker, "<script>\n" + pdf + "\n</script>", 1)

# Keep the worker as base64 text so the HTML stays a single portable file.
if '<script id="pdfWorkerB64"' not in src:
    src = src.replace(
        "</body>",
        '<script id="pdfWorkerB64" type="text/plain">' + worker + "</script>\n</body>",
        1,
    )

out_path.parent.mkdir(parents=True, exist_ok=True)
out_path.write_text(src, encoding="utf-8")
print("built", out_path, out_path.stat().st_size, "bytes")
