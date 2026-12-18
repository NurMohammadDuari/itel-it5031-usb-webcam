#!/usr/bin/env python3
"""08_merge_report.py — merge cover + body into the final report PDF (A4-normalized)."""
from pypdf import PdfReader, PdfWriter

A4_W, A4_H = 595.28, 841.89


def normalize(page):
    box = page.mediabox
    w, h = float(box.width), float(box.height)
    if abs(w - A4_W) > 0.1 or abs(h - A4_H) > 0.1:
        page.scale_to(A4_W, A4_H)
    return page


def main():
    writer = PdfWriter()
    cover = PdfReader("/home/z/my-project/work/cover.pdf").pages[0]
    writer.add_page(normalize(cover))
    for page in PdfReader("/home/z/my-project/work/report_body.pdf").pages:
        writer.add_page(normalize(page))
    writer.add_metadata({
        "/Title": "ITEL IT5031 USB Webcam Feasibility Report",
        "/Author": "Z.ai",
        "/Creator": "Z.ai",
        "/Subject": "Read-only firmware reverse-engineering feasibility analysis (SC6531E)",
    })
    out = "/home/z/my-project/download/IT5031-USB-Webcam-Feasibility-Report.pdf"
    with open(out, "wb") as f:
        writer.write(f)
    print("OK:", out, "pages:", 1 + len(PdfReader("/home/z/my-project/work/report_body.pdf").pages))


if __name__ == "__main__":
    main()
