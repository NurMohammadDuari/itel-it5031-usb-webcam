#!/usr/bin/env python3
"""
07_generate_report.py — body PDF for the IT5031 USB-webcam feasibility report.
ReportLab + TocDocTemplate + multiBuild. Cover is generated separately
(HTML/Playwright) and merged afterwards. Read-only with respect to firmware.
"""
import hashlib
import os
import sys

from reportlab.lib import colors
from reportlab.lib.enums import TA_CENTER, TA_JUSTIFY, TA_LEFT
from reportlab.lib.pagesizes import A4
from reportlab.lib.styles import ParagraphStyle
from reportlab.lib.units import inch
from reportlab.pdfbase import pdfmetrics
from reportlab.pdfbase.pdfmetrics import registerFontFamily
from reportlab.pdfbase.ttfonts import TTFont
from reportlab.platypus import (CondPageBreak, Flowable, KeepTogether,
                                PageBreak, Paragraph, SimpleDocTemplate,
                                Spacer, Table, TableStyle)
from reportlab.platypus.tableofcontents import TableOfContents

PDF_SKILL_DIR = "/home/z/my-project/skills/pdf"
sys.path.insert(0, os.path.join(PDF_SKILL_DIR, "scripts"))
from pdf import install_font_fallback  # noqa: E402

# ------------------------------------------------------------------ fonts
FONT_DIR = "/usr/share/fonts"
pdfmetrics.registerFont(TTFont("NotoSerifSC", f"{FONT_DIR}/truetype/noto-serif-sc/NotoSerifSC-Regular.ttf"))
pdfmetrics.registerFont(TTFont("NotoSerifSC-Bold", f"{FONT_DIR}/truetype/noto-serif-sc/NotoSerifSC-Bold.ttf"))
pdfmetrics.registerFont(TTFont("Noto Sans SC", f"{FONT_DIR}/truetype/chinese/NotoSansSC-Regular.ttf"))
pdfmetrics.registerFont(TTFont("Noto Sans SC Bold", f"{FONT_DIR}/truetype/chinese/NotoSansSC-Bold.ttf"))
pdfmetrics.registerFont(TTFont("FreeSerif", f"{FONT_DIR}/truetype/freefont/FreeSerif.ttf"))
pdfmetrics.registerFont(TTFont("FreeSerif-Bold", f"{FONT_DIR}/truetype/freefont/FreeSerifBold.ttf"))
pdfmetrics.registerFont(TTFont("FreeSerif-Italic", f"{FONT_DIR}/truetype/freefont/FreeSerifItalic.ttf"))
pdfmetrics.registerFont(TTFont("FreeSerif-BoldItalic", f"{FONT_DIR}/truetype/freefont/FreeSerifBoldItalic.ttf"))
pdfmetrics.registerFont(TTFont("DejaVuSans", f"{FONT_DIR}/truetype/dejavu/DejaVuSansMono.ttf"))
registerFontFamily("NotoSerifSC", normal="NotoSerifSC", bold="NotoSerifSC-Bold")
registerFontFamily("Noto Sans SC", normal="Noto Sans SC", bold="Noto Sans SC Bold")
registerFontFamily("FreeSerif", normal="FreeSerif", bold="FreeSerif-Bold",
                   italic="FreeSerif-Italic", boldItalic="FreeSerif-BoldItalic")
registerFontFamily("DejaVuSans", normal="DejaVuSans", bold="DejaVuSans")
install_font_fallback()

# ------------------------------------------------- cascade palette (cold)
PAGE_BG = colors.HexColor("#eff0f1")
SECTION_BG = colors.HexColor("#f0f1f2")
CARD_BG = colors.HexColor("#e4e7e8")
TABLE_STRIPE = colors.HexColor("#ebedee")
HEADER_FILL = colors.HexColor("#334650")
COVER_BLOCK = colors.HexColor("#5a7886")
BORDER = colors.HexColor("#b8c8cf")
ICON = colors.HexColor("#52798c")
ACCENT = colors.HexColor("#3681a6")
ACCENT_2 = colors.HexColor("#b43a4e")
TEXT_PRIMARY = colors.HexColor("#1a1b1c")
TEXT_MUTED = colors.HexColor("#6f7578")
SEM_SUCCESS = colors.HexColor("#46875c")
SEM_ERROR = colors.HexColor("#92453e")

# ---------------------------------------------------------------- layout
MARGIN = 0.95 * inch
PAGE_W, PAGE_H = A4
AVAIL_W = PAGE_W - 2 * MARGIN
AVAIL_H = PAGE_H - 2 * MARGIN
H1_THRESHOLD = AVAIL_H * 0.25

DOC_TITLE = "ITEL IT5031 USB Webcam Feasibility Report"
AUTHOR = "IT5031 Research Handoff Chain"

# ---------------------------------------------------------------- styles
S = {}
S["body"] = ParagraphStyle("body", fontName="FreeSerif", fontSize=10.5,
                           leading=16.5, alignment=TA_JUSTIFY,
                           textColor=TEXT_PRIMARY, spaceAfter=8)
S["h1"] = ParagraphStyle("h1", fontName="FreeSerif-Bold", fontSize=19,
                         leading=24, textColor=HEADER_FILL,
                         spaceBefore=18, spaceAfter=10)
S["h2"] = ParagraphStyle("h2", fontName="FreeSerif-Bold", fontSize=13.5,
                         leading=18, textColor=HEADER_FILL,
                         spaceBefore=14, spaceAfter=7)
S["bullet"] = ParagraphStyle("bullet", parent=S["body"], alignment=TA_LEFT,
                             leftIndent=16, bulletIndent=4, spaceAfter=5,
                             bulletFontName="FreeSerif", bulletFontSize=10.5)
S["mono"] = ParagraphStyle("mono", fontName="DejaVuSans", fontSize=8.5,
                           leading=12, textColor=TEXT_PRIMARY, alignment=TA_LEFT)
S["caption"] = ParagraphStyle("caption", fontName="FreeSerif", fontSize=8.5,
                              leading=11.5, textColor=TEXT_MUTED,
                              alignment=TA_CENTER, spaceBefore=3, spaceAfter=6)
S["quote"] = ParagraphStyle("quote", fontName="FreeSerif-Italic", fontSize=10.5,
                            leading=16, leftIndent=24, textColor=TEXT_PRIMARY,
                            borderPadding=6, spaceAfter=8)
S["th"] = ParagraphStyle("th", fontName="FreeSerif", fontSize=9,
                         leading=12, textColor=colors.white, alignment=TA_LEFT)
S["td"] = ParagraphStyle("td", fontName="FreeSerif", fontSize=9,
                         leading=12.5, textColor=TEXT_PRIMARY, alignment=TA_LEFT)
S["tdc"] = ParagraphStyle("tdc", parent=S["td"], alignment=TA_CENTER)
S["tdm"] = ParagraphStyle("tdm", fontName="DejaVuSans", fontSize=8,
                          leading=11.5, textColor=TEXT_PRIMARY, alignment=TA_LEFT)
S["stat"] = ParagraphStyle("stat", fontName="FreeSerif-Bold", fontSize=17,
                           leading=21, textColor=ACCENT, alignment=TA_CENTER)
S["statlabel"] = ParagraphStyle("statlabel", fontName="FreeSerif", fontSize=8,
                                leading=10.5, textColor=TEXT_MUTED, alignment=TA_CENTER)
S["tocH1"] = ParagraphStyle("tocH1", fontName="FreeSerif", fontSize=11.5,
                            leading=17, leftIndent=6, textColor=TEXT_PRIMARY)
S["tocH2"] = ParagraphStyle("tocH2", fontName="FreeSerif", fontSize=10,
                            leading=15, leftIndent=26, textColor=TEXT_MUTED)
S["tocTitle"] = ParagraphStyle("tocTitle", fontName="FreeSerif-Bold", fontSize=17,
                               leading=22, textColor=HEADER_FILL, spaceAfter=14)


# ------------------------------------------------------------ doc template
class BodyStartMarker(Flowable):
    """Zero-size marker; afterFlowable records the page where the body begins."""
    _is_body_start = True

    def wrap(self, aw, ah):
        return (0, 0)

    def draw(self):
        pass


class TocDocTemplate(SimpleDocTemplate):
    def __init__(self, *a, **kw):
        SimpleDocTemplate.__init__(self, *a, **kw)
        self.body_start_page = None

    def afterFlowable(self, flowable):
        if getattr(flowable, "_is_body_start", False) and self.body_start_page is None:
            self.body_start_page = self.page
        if hasattr(flowable, "bookmark_name"):
            level = getattr(flowable, "bookmark_level", 0)
            text = getattr(flowable, "bookmark_text", "")
            key = getattr(flowable, "bookmark_key", "")
            self.notify("TOCEntry", (level, text, self.page, key))


ROMAN = {1: "i", 2: "ii", 3: "iii", 4: "iv", 5: "v", 6: "vi", 7: "vii",
         8: "viii", 9: "ix", 10: "x"}


def page_decorator(canvas, doc):
    canvas.saveState()
    # header: title left + accent rule
    canvas.setFont("FreeSerif", 7.5)
    canvas.setFillColor(TEXT_MUTED)
    canvas.drawString(MARGIN, PAGE_H - 0.55 * inch, DOC_TITLE)
    canvas.setStrokeColor(ACCENT)
    canvas.setLineWidth(1.2)
    canvas.line(MARGIN, PAGE_H - 0.62 * inch, PAGE_W - MARGIN, PAGE_H - 0.62 * inch)
    # footer: author left, page number right, light rule above
    canvas.setStrokeColor(BORDER)
    canvas.setLineWidth(0.5)
    canvas.line(MARGIN, 0.62 * inch, PAGE_W - MARGIN, 0.62 * inch)
    canvas.setFont("FreeSerif", 7.5)
    canvas.setFillColor(TEXT_MUTED)
    canvas.drawString(MARGIN, 0.45 * inch, AUTHOR)
    bsp = doc.body_start_page
    if bsp is None or doc.page < bsp:
        label = ROMAN.get(doc.page, str(doc.page))
    else:
        label = str(doc.page - bsp + 1)
    canvas.drawRightString(PAGE_W - MARGIN, 0.45 * inch, label)
    canvas.restoreState()


# ---------------------------------------------------------------- helpers
def heading(text, level=0):
    key = "h_" + hashlib.md5(text.encode()).hexdigest()[:8]
    style = S["h1"] if level == 0 else S["h2"]
    p = Paragraph('<a name="%s"/><b>%s</b>' % (key, text), style)
    p.bookmark_name = key
    p.bookmark_level = level
    p.bookmark_text = text
    p.bookmark_key = key
    return p


def h1(story, text, first_para=None):
    story.append(CondPageBreak(H1_THRESHOLD))
    hd = heading(text, 0)
    if first_para is not None:
        story.append(KeepTogether([hd, first_para]))
    else:
        story.append(hd)


def h2(story, text, first_para=None):
    hd = heading(text, 1)
    if first_para is not None:
        story.append(KeepTogether([hd, first_para]))
    else:
        story.append(hd)


def para(text):
    return Paragraph(text, S["body"])


def bullets(story, items):
    for it in items:
        story.append(Paragraph(it, S["bullet"], bulletText="\u2013"))


def mono(s):
    return "<font name='DejaVuSans' size='8'>%s</font>" % s


def make_table(story, headers, rows, ratios, caption=None, mono_cols=()):
    assert abs(sum(ratios) - 1.0) < 1e-6, "ratios must sum to 1"
    widths = [r * AVAIL_W for r in ratios]
    assert sum(widths) <= AVAIL_W + 0.5
    data = [[Paragraph("<b>%s</b>" % h, S["th"]) for h in headers]]
    for row in rows:
        cells = []
        for ci, cell in enumerate(row):
            if ci in mono_cols:
                cells.append(Paragraph(mono(str(cell)), S["tdm"]))
            else:
                cells.append(Paragraph(str(cell), S["td"]))
        data.append(cells)
    t = Table(data, colWidths=widths, repeatRows=1, hAlign="CENTER")
    style = [
        ("BACKGROUND", (0, 0), (-1, 0), HEADER_FILL),
        ("TEXTCOLOR", (0, 0), (-1, 0), colors.white),
        ("GRID", (0, 0), (-1, -1), 0.5, BORDER),
        ("VALIGN", (0, 0), (-1, -1), "MIDDLE"),
        ("LEFTPADDING", (0, 0), (-1, -1), 6),
        ("RIGHTPADDING", (0, 0), (-1, -1), 6),
        ("TOPPADDING", (0, 0), (-1, -1), 4.5),
        ("BOTTOMPADDING", (0, 0), (-1, -1), 4.5),
    ]
    for i in range(1, len(data)):
        style.append(("BACKGROUND", (0, i), (-1, i),
                      colors.white if i % 2 == 1 else TABLE_STRIPE))
    t.setStyle(TableStyle(style))
    out = [Spacer(1, 10), t]
    if caption:
        out += [Paragraph(caption, S["caption"])]
    out += [Spacer(1, 8)]
    if story is not None:
        story.extend(out)
        return None
    return out


def callout(story, big, label):
    box = Table([[Paragraph("<b>%s</b>" % big, S["stat"])],
                 [Paragraph(label, S["statlabel"])]], colWidths=[300])
    box.setStyle(TableStyle([
        ("BACKGROUND", (0, 0), (-1, -1), CARD_BG),
        ("BOX", (0, 0), (-1, -1), 1, ACCENT),
        ("TOPPADDING", (0, 0), (-1, 0), 10),
        ("BOTTOMPADDING", (0, 1), (-1, 1), 10),
        ("TOPPADDING", (0, 1), (-1, 1), 2),
        ("BOTTOMPADDING", (0, 0), (-1, 0), 2),
        ("VALIGN", (0, 0), (-1, -1), "MIDDLE"),
    ]))
    box.hAlign = "CENTER"
    story.append(Spacer(1, 6))
    story.append(KeepTogether(box))
    story.append(Spacer(1, 10))


# ---------------------------------------------------------------- content
story = []

# --- TOC page (front matter, roman numbering) ---
story.append(Paragraph("<b>Table of Contents</b>", S["tocTitle"]))
toc = TableOfContents()
toc.levelStyles = [S["tocH1"], S["tocH2"]]
story.append(toc)
story.append(PageBreak())
story.append(BodyStartMarker())

# =========================================================== 1. Executive
h1(story, "1. Executive Summary", para(
    "This report continues the read-only reverse-engineering of the itel IT5031 "
    "(Spreadtrum/Unisoc SC6531E, MOCOR_16A.Itel_W18.19.4_Debug) and answers the standing "
    "question: can this phone expose its built-in camera over USB as a PC webcam? Every "
    "conclusion below was re-derived from the two 4 MiB flash dumps rather than inherited "
    "from the prior handoff, using independently verified hashes and a reference "
    "decompression implementation. Nothing was flashed, written, or modified; the dumps "
    "were treated as immutable throughout."))

story.append(para(
    "The verdict is negative on unlocking and positive on implementability. The firmware "
    "ships exactly four USB functions - the boot/download loader (PID 1782:4D00), an "
    "alternate boot identity (1782:3D00), a diagnostic virtual COM port (1782:3D02), and "
    "the U-Disk mass-storage function (1782:4D01), optionally composed with the diagnostic "
    "interface. There is no USB video class code anywhere in the image: no video-class "
    "interface descriptor, no class-specific video descriptors, no isochronous or video "
    "bulk endpoint, and no occurrence of the legacy SCI camera identity 1782:4D04 in any "
    "decompressed region. The PC Camera entry that survives in the USB application menu is "
    "a UI resource only; the transport it would need does not exist in this build. "
    "Forcing the menu state or patching the denial message cannot create a webcam."))

story.append(para(
    "Implementation from scratch is nevertheless realistic, because every layer the "
    "webcam needs already exists and is now mapped: the USB device driver with an "
    "endpoint registry (EP0 control plus EP1-EP4 bulk) lives in the decompressed init "
    "region at 0x042C9D10; the descriptor provider in the kernel is a small, fully "
    "decoded switch that can serve additional descriptor sets; the camera pipeline from "
    "sensor to hardware JPEG encoding (VLC/BSM) to the MJPG_ENC task is intact and is "
    "already used by the video recorder. What is missing is only the glue: a video "
    "descriptor set, class-request handling, and a frame pump between the JPEG encoder "
    "and a bulk IN endpoint. The boot ROM download mode (1782:4D00) is independent of the "
    "user firmware, so any future modification remains recoverable via RAM-load testing "
    "before any flash write. No working firmware is claimed or produced by this report; "
    "the accompanying UVC reference code compiles but is explicitly not flashable."))

story.append(para(
    "Since the first edition of this report, the reference code was finished to v1.1 "
    "and cross-checked line by line against the upstream sources that produce and "
    "consume these descriptors - the Linux kernel's UVC class header and host driver, "
    "and the open-source Spreadtrum flash tooling (Section 10). That audit confirmed "
    "every descriptor size macro and surfaced one real defect, a probe/commit wire "
    "layout that followed the UVC 1.0 convention while the descriptors declare UVC 1.1; "
    "it is fixed, re-tested, and documented. More decisively, the previously unverified "
    "USB device-controller register map for the SC6531E was located on GitHub - "
    "fpdoom's usbio.c, distributed verbatim in a barebox RFC patch series - which is "
    "USB device code that provably ran on SC6531E silicon in exactly the RAM-load "
    "context these experiments use (Section 11). The HAL was rewritten from that "
    "source, the ARM926 build harness was written, and the beacon payload was "
    "cross-compiled into a real binary, uvc_beacon.bin (9,616 bytes), ready to load "
    "with spd_dump. The package now also carries the RAM-only experiment kit: a "
    "concrete, flash-free procedure for running the first new code on the phone "
    "through boot ROM download mode, with the beacon payload, a runbook, and "
    "host-side acceptance checks (Section 12). Sections 10-12 are new in this "
    "edition; Sections 1-9 are unchanged except for the correction noted in W2."))

callout(story, "Not unlockable - implementable",
        "No dormant video transport exists in this build; the webcam function must be "
        "written and integrated, then validated by RAM-load before any flash.")

make_table(story,
    ["Metric", "Result"],
    [
        ["Flash dumps verified (SHA-256 match to handoff)", "2 of 2"],
        ["Compressed regions located and decompressed", "5 of 5 (100% of 4,194,304 bytes classified)"],
        ["CAPN entries decompressed (user / rsrc)", "902 + 210 (LZMA, props 0x5A)"],
        ["USB function descriptor sets found", "4 PIDs (4D00, 3D00, 3D02, 4D01)"],
        ["USB video class descriptors found", "0 (absence re-verified across all regions)"],
        ["Legacy SCI camera PID 4D04 occurrences", "0 (full dump, byte-level search)"],
        ["Camera capture / MJPEG evidence items verified", "19 of 19 string artifacts, all entry-attributed"],
    ],
    [0.62, 0.38], caption="Table 1-1. Headline results of this analysis pass.")

# =========================================================== 2. Scope
h1(story, "2. Scope, Evidence, and Method", para(
    "The evidence base is unchanged from the handoff: two complete 4 MiB reads of the "
    "device flash, it5031-first4m.bin and it5031-second-read.bin, plus the previously "
    "extracted regions and decompilation notes. Both dumps were re-hashed in this pass "
    "and match the handoff values exactly, so every artifact referenced here traces to "
    "the same physical device. The two reads differ only in the dynamic tail: the first "
    "differing byte is at 0x3B7FFC, with 1 changed byte in the 0x3B0000 block, 207 in the "
    "0x3C0000 block, and 78,229 spread across the 0x3D0000-0x3FFFFF blocks (26,550 + "
    "13,593 + 38,086 per 64 KiB block). The handoff figure of 78,229 for the tail is "
    "therefore confirmed; the executable firmware area below 0x3B0000 is byte-identical "
    "between reads."))

make_table(story,
    ["Artifact", "Size (bytes)", "SHA-256 (first 16 hex)"],
    [
        ["it5031-first4m.bin", "4,194,304", "14b843ec08023f14..."],
        ["it5031-second-read.bin", "4,194,304", "5d94b1d2c9b20ae8..."],
    ],
    [0.34, 0.22, 0.44], caption="Table 2-1. Verified dump inventory (hashes match the handoff).",
    mono_cols=(2,))

story.append(para(
    "Method. All parsing was re-implemented rather than trusted: the container walk "
    "(boot header, TRAPGAMI, init table, DRPS/COLB/CAPN) follows the public SC6531E "
    "layout conventions, and decompression uses the reference Spreadtrum algorithms "
    "verbatim - the lzdec3 token stream for boot init regions and a Spreadtrum-variant "
    "LZMA1 (props byte 0x5A, no matched-literal context) for CAPN entries and the kern "
    "image. Every decompressed output was byte-compared against the prior extraction, "
    "closing the provenance chain end to end. Code analysis used Capstone for both ARM "
    "and Thumb modes; call sites were located through literal-pool cross-references "
    "rather than guessed. Disassembly work is concentrated in the kernel (0x04000000 "
    "load base, confirmed by 798 self-referential pointer words) and the decompressed "
    "init region (load address 0x042C9D10, from the boot init table)."))

bullets(story, [
    "Read-only discipline: no flash, erase, NV write, or device communication was performed; "
    "all analysis ran on local copies of the dumps.",
    "Addresses and offsets were re-verified from the raw bytes before use; where this pass "
    "corrects a handoff detail, the correction is stated explicitly (Section 3.3).",
    "The included UVC reference code from the toolkit was reviewed as reference only; it is "
    "not, and is not claimed to be, flashable firmware.",
])

# =========================================================== 3. Firmware map
h1(story, "3. Firmware Map and Compressed-Region Audit", para(
    "The 4 MiB container is now fully classified: every byte range is attributed either "
    "to a verified structure, to a decompressed stream, or to dynamic NV/storage data. "
    "The boot image (ps.bin, flash 0x000000-0x0A018B) executes in place through the "
    "flash XIP window at MCU address 0x00000000 and carries the boot code, flash "
    "support tables, LCD configuration, keymap, and the first two USB descriptor sets. "
    "The kernel image (kern.bin) is stored as one LZMA stream at flash 0x389CA4 and "
    "decompresses to 280,224 bytes at RAM 0x04000000. The user MMI image and the "
    "resource image are CAPN containers of individually LZMA-compressed 4 KiB-maximum "
    "entries stored behind the user DRPS at 0xB4C44. The table below is the definitive "
    "map produced by this pass."))

make_table(story,
    ["Flash range", "Content", "Verification"],
    [
        ["0x000000-0x0A018C", "ps.bin boot image (XIP at 0x0)", "matches prior extraction byte-exact"],
        ["0x0A018C-0x0AF69C", "init_04047000 (copy to 0x04047000; audio service)", "matches prior extraction"],
        ["0x0AF69C-0x0B4764", "lzdec3 stream to 0x042C9D10 (USB driver + shared state)", "re-decompressed, 20,848 bytes consumed, output identical"],
        ["0x0B4764-0x0B480C", "168-byte unconsumed lzdec3 slack", "classified as container padding"],
        ["0x0B480C-0x0B4C44", "init copies to 0x40000000 / 0x40002000", "match prior extraction"],
        ["0x0B4C44-0x389C6C", "user DRPS: CAPN user (902 entries) + CAPN rSso (210)", "all 1,112 entries decompressed; totals match user.bin / rsrc.bin"],
        ["0x389C6C-0x389C94", "user/rsrc COLB directory", "parsed and verified"],
        ["0x389CA4-0x3A7A39", "kern IMAG single LZMA stream", "re-decompressed, output identical to kern.bin"],
        ["0x3A7A5C-0x3B0000", "audio EQ parameter tables, version strings (V1.0.1-B7)", "string-scan classified"],
        ["0x3B0000-0x400000", "NV / storage blocks (incl. IMEI records), FAT12 boot template at 0x3F8038", "dynamic data; not used as patch source"],
    ],
    [0.24, 0.44, 0.32], caption="Table 3-1. Complete 4 MiB region map (coverage 4,194,304 of 4,194,304 bytes).",
    mono_cols=(0,))

h2(story, "3.1 Decompression results", para(
    "Five independent decompression runs reproduce the prior extraction byte-for-byte, "
    "which both validates the reference algorithms against this container and proves "
    "that nothing inside the compressed regions was left unexamined. The user CAPN "
    "entries use LZMA properties 0x5A (lc=0, lp=0, pb=2) with a 16 MiB declared "
    "dictionary; per-entry decompressed sizes range up to 4,096 bytes, and the "
    "entry-offset table arithmetic checks exactly (COLB size minus CAPN data size equals "
    "four bytes per entry). The kern image is a single LZMA stream of 122,261 compressed "
    "bytes expanding to 280,224."))

make_table(story,
    ["Stream", "Compressed", "Decompressed", "Prior extraction match"],
    [
        ["init_042c9d10 (lzdec3)", "20,848 B", "56,260 B", "byte-identical"],
        ["user CAPN, 902 entries", "2,466,536 B", "3,691,024 B", "byte-identical"],
        ["rSso CAPN, 210 entries", "494,480 B", "857,492 B", "byte-identical"],
        ["kern IMAG (LZMA)", "122,261 B", "280,224 B", "byte-identical"],
        ["ps.bin (stored)", "-", "655,756 B", "byte-identical"],
    ],
    [0.30, 0.22, 0.22, 0.26], caption="Table 3-2. Compressed-region decompression audit.",
    mono_cols=(1, 2))

h2(story, "3.2 Boot structure", para(
    "The boot header decodes as follows: the entry vector word sits at offset 0x24 "
    "(value 0x78DC8) behind the 0x20 marker '2566'; TRAPGAMI at 0x434 names the kern "
    "DRPS at 0x389C94 and the user DRPS at 0xB4C44; HGAM.CFS at 0x4B4 declares a single "
    "4 MiB chip-select (cs0 id 0xEF4016). The init table at 0x9FFF0 holds seven entries "
    "that were verified byte-exact: two copies, one lzdec3 decompression, and four zero "
    "fills covering the BSS ranges up to 0x043C0000. This corrects a minor reading in "
    "the earlier scan log, which listed the decoder routine addresses (0x5A8, 0x604, "
    "0x62C) where a reader could mistake them for table entries."))

h2(story, "3.3 Corrections to prior notes", para(
    "Three small corrections arose from re-derivation. First, the PC-camera denial "
    "string is at rsrc.bin offset 0x5F628 (the earlier report cited 0x5F748; the audit "
    "file already carried the correct 0x5F628). Second, the boot entry vector is the "
    "word at 0x24, not at 0x00. Third, the two 4 MiB reads differ in three 64 KiB blocks "
    "of the tail plus one byte at 0x3B7FFC; the aggregate count 78,229 previously quoted "
    "for 0x3D0000-0x3FFFFF is correct but the 0x3B and 0x3C block differences were not "
    "itemized. None of these changes affects any conclusion."))

# =========================================================== 4. USB stack
h1(story, "4. USB Stack Architecture", para(
    "The USB stack spans two images with a clean division of labor. The kernel hosts the "
    "USB service task layer: the strings Q_USB and T_USBSERVICE_HANDLER sit at kernel "
    "offsets 0xF300 and 0xF308, followed at 0xF320 by a ten-word table whose first word "
    "is a pointer into the init region (0x042CF1BC) and whose remaining words are nine "
    "service message identifiers (0x40A, 0x404-0x407, 0x409, 0x40E, 0x40F, 0x411). The "
    "message-builder functions right after the table allocate 16-byte messages, stamp "
    "them with an identifier of the form 0xFxxx, and post them through the kernel queue "
    "primitives - this is the channel through which the rest of the system commands the "
    "USB stack."))

story.append(para(
    "The driver itself lives in the decompressed init region loaded at 0x042C9D10 "
    "(56,260 bytes of code and data, with BSS extending to 0x043C0000). It contains the "
    "controller register access with base 0x20A00000, the endpoint registry, and the "
    "runtime state blocks shared with the kernel and the user image. The endpoint "
    "registry is particularly legible: at 0x042CC71C the driver holds a table of ten "
    "pointers to the kernel strings 'ep0' through 'ep9', confirming a control endpoint "
    "plus nine data endpoints in the controller model. Kernel cross-references into this "
    "region include 0x042CF1BC/C0 (service state), 0x042CC71C (endpoint names), "
    "0x042D1760/0x042D1768/0x042D1784 (descriptor configuration block), and "
    "0x042D4930 (mode flags). The user image also reaches this region directly: the IMG "
    "frame-mutex code at user.bin 0x8B7E loads its mutex handle from 0x042CCFB8, so the "
    "camera subsystem shares this driver region's data area."))

h2(story, "4.1 Descriptor provider", para(
    "Descriptor delivery is centralized in one ARM-mode kernel function cluster around "
    "0x04015FE4, reached from the driver through the pointers at 0x042D1760. The "
    "function takes the requested descriptor type in the high byte of its argument and "
    "switches on three cases. Type 1 (device) calls three mode probes at 0x400EB68, "
    "0x400EB48, and 0x400EB74, which read a USB state block and report the active boot "
    "or diagnostic stage; the result selects one of three static device descriptors "
    "with PIDs 4D00, 3D00, or 3D02. Type 2 (configuration) serves either the static "
    "templates or one of six runtime configuration buffers that live in the init region "
    "around 0x042D1740-0x042D1828, capping the served length at 0x37 (55) bytes. Type 3 "
    "(string) serves the language ID, the manufacturer string 'Spreadtrum  ', the "
    "product string 'USB_Virtual Com', and a serial number produced in the init region. "
    "All video-capable enumeration would have to flow through this switch; it contains "
    "no video path."))

make_table(story,
    ["PID (VID 1782)", "Class", "Endpoints", "Purpose", "Descriptor location"],
    [
        ["4D00", "0xFF vendor", "EP3 IN, EP4 OUT bulk (alt: EP3 IN, EP2 OUT)", "Boot / FDL download", "ps.bin 0x81025; kern.bin 0x42F20"],
        ["3D00", "0xFF vendor", "EP3 IN, EP2 OUT bulk", "Alternate boot identity", "kern.bin 0x42F34"],
        ["3D02", "0xFF vendor", "EP3 IN, EP2 OUT bulk", "USB Virtual COM diagnostics", "kern.bin 0x42FA8"],
        ["4D01", "0x08/0x06/0x50 MSC", "EP1 IN, EP2 OUT bulk (FS and HS variants)", "U-Disk mass storage", "ps.bin 0x89D9C + configs 0x89D5C/0x89D7C"],
        ["4D01 composite", "MSC + vendor", "EP1 IN, EP2 OUT, EP3 IN, EP4 OUT", "U-Disk with concurrent diagnostics", "kern.bin 0x42E40 / 0x42EB0"],
    ],
    [0.14, 0.15, 0.30, 0.22, 0.19],
    caption="Table 4-1. Complete USB function inventory. This is the entire set; nothing video-class exists.",
    mono_cols=(0, 4))

h2(story, "4.2 Message and mode plumbing", para(
    "The mode probes compare a state word against the boot stages (values 0, 1, and 3), "
    "and a veneer table at 0x4030D48 trampolines into the ps.bin image for one check, "
    "confirming that the boot ROM stage participates in mode selection. The nine service "
    "message identifiers in the table at 0xF320 plus the two builder functions give the "
    "user-side USB application (Section 6.3) a fixed command vocabulary. No identifier, "
    "state value, or configuration slot corresponds to a camera function: the six "
    "runtime configuration buffers are filled by the driver from the four template "
    "families listed in Table 4-1, and nothing else writes them."))

# =========================================================== 5. UVC search
h1(story, "5. UVC and Camera-Transport Search Results", para(
    "The mandate asked for UVC descriptors, class requests, and streaming endpoints. "
    "The search covered every decompressed region - ps.bin, kern.bin, all 902 user "
    "entries, all 210 rsrc entries, both init regions, and the raw tail - using "
    "structural descriptor parsing rather than string matching alone. A structural scan "
    "walks claimed configuration descriptors (0x09 0x02 with a sane wTotalLength) and "
    "validates that the enclosed interface descriptors (0x09 0x04) match the declared "
    "interface count and numbering, then records each interface class/subclass/protocol "
    "triple. Across all regions this produced exactly the vendor and MSC interfaces of "
    "Table 4-1 and nothing else."))

make_table(story,
    ["Search", "Scope", "Result"],
    [
        ["Interface class 0x0E (video) chains", "all regions, structural parse", "0 valid chains (2 raw byte matches triaged as coincidental data)"],
        ["CS_VIDEO descriptor 0x24 subtypes 1-7", "all regions", "0"],
        ["bcdUVC 0x0100-0x0115 after 0x24 0x01", "all regions", "0"],
        ["YUY2 uncompressed GUID / MJPG fourcc", "all regions", "0 GUID; MJPG only in recorder format tables"],
        ["PID bytes 82 17 04 4D (1782:4D04)", "full 4 MiB dump", "0 occurrences"],
        ["'SCI USB Camera' / 'scicamd' strings", "all regions", "0"],
        ["Isochronous endpoints (bmAttributes 0x01)", "all regions", "0 (all endpoints bulk)"],
        ["UVC-class request bytes (bm 0x21/0xA1)", "all regions", "byte hits exist in code but none near any video structure; treated as noise"],
    ],
    [0.36, 0.28, 0.36], caption="Table 5-1. Video-transport absence evidence.")

story.append(para(
    "Two byte-level candidates for class 0x0E were examined individually and rejected: "
    "ps.bin 0x2BE40 and rsrc.bin 0x9E772 are adjacent-byte coincidences inside non-USB "
    "data. The single 'UVC' text fragment in ps.bin at 0x95F3D, noted in the prior "
    "report, was re-examined in context: it sits inside a high-entropy parameter table "
    "whose bytes happen to spell the letters; it is not a descriptor, string descriptor, "
    "or code identifier. The conclusion from the handoff therefore stands on much "
    "stronger evidence now: this build ships no UVC implementation and no legacy SCI "
    "camera transport. The drvsky driver listing that identifies the legacy camera "
    "hardware ID as USB\\VID_1782&PID_4D04 remains a valid discriminator for live "
    "testing, but the firmware side of that mode is not present in this image."))

# =========================================================== 6. Camera path
h1(story, "6. Camera Capture and MJPEG Pipeline", para(
    "The camera subsystem is complete for local capture and recording, and every "
    "artifact in the chain was verified and attributed to its CAPN entry. At the bottom, "
    "the sensor layer carries a SENSOR SYNC MUTEX and sensor version strings. Above it, "
    "the IMG frame machinery guards frame buffers with two named mutexes, "
    "IMG_GET_FRAME_MUTEX and IMG_GET_INFO_MUTEX, whose handles are stored in the init "
    "region's shared data area at 0x042CCFB8; the disassembled accessor at user.bin "
    "0x8B7E takes the mutex, performs the frame operation, and releases it. The DCAMERA "
    "task (queue name 'DCAMERA Queue', task name 'T_DCAMERA', plus a 'DCAMERA Timer') "
    "consumes capture events, and completion is signaled through a 'capture callback "
    "semaphore' paired with a 'callback audio semaphore'."))

make_table(story,
    ["Pipeline stage", "Evidence (user.bin offset)", "CAPN entry"],
    [
        ["Sensor control", "SENSOR SYNC MUTEX (0x2A5920)", "677"],
        ["Frame buffer mutex ops", "IMG_GET_FRAME_MUTEX / IMG_GET_INFO_MUTEX (0x8BA0 / 0x8BB4)", "8"],
        ["Capture completion", "capture callback semaphore (0x21A5EC)", "538"],
        ["Camera task", "DCAMERA Queue / T_DCAMERA (0x238574 / 0x238584)", "568"],
        ["JPEG hardware codec", "JPEG_DEC_ENC_SEMAP (0x9D024); JPEG_CTL / BSM / VLC polling (0x11B894)", "157 / 283"],
        ["JPEG encoder wrapper", "'jpg encoder wrapper module' (0x119800)", "281"],
        ["MJPEG encode task", "MJPG_ENC queue (0x119850)", "281"],
        ["Recorder formats", "wavf MJPG h263 mp4v udisk table (0x9AC30)", "154"],
        ["MP4 mux", "VideoHandler (0x140364)", "320"],
    ],
    [0.30, 0.48, 0.22], caption="Table 6-1. Verified camera pipeline with CAPN entry attribution.",
    mono_cols=(1,))

story.append(para(
    "Three facts matter for a webcam. First, JPEG encoding is hardware-assisted: the "
    "wrapper module notes that encoding runs on the DSP, and the codec layer polls the "
    "VLC (variable-length coding) and BSM (bitstream manager) blocks to completion, so "
    "compressed MJPEG frames are produced by the existing recorder path without CPU "
    "software encoding. Second, the format table that the recorder uses already includes "
    "MJPG alongside h263 and mp4v, meaning MJPEG elementary streams are a supported "
    "output shape of this stack. Third, the frame buffers flow through mutex-protected, "
    "semaphore-signaled handoffs - exactly the ownership discipline a USB pump would "
    "need to borrow one buffer per frame without disturbing the recorder. The missing "
    "piece is solely the consumer: no code path hands a frame or an encoded JPEG to any "
    "USB endpoint."))

h2(story, "6.1 USB application modes on the user side", para(
    "The USB application selector is a resource-backed dialog: rsrc.bin entry 187 "
    "contains 'Please select USB application' immediately followed by the option list "
    "ending in 'U Disk' and 'PC Camera' and a 'Start' label, and entry 95 carries the "
    "two policy-denial sentences ('Current application doesn't allow to start PC "
    "camera!' at 0x5F628 and the U-disk twin at 0x5F5F4). The prior decompilation of the "
    "handler chain (sub_2942a reading state at dat_29744+0x18, dispatching state 3 "
    "through sub_29280 into sub_20f7c8, which prepares a storage/USB context and fails "
    "with 0x17 or 0xB) remains consistent with this pass's findings: the chosen mode "
    "reaches storage setup code, not a video transport. On the observed device the "
    "selector offers Charging and U-Disk only, which matches the descriptor inventory - "
    "the PC Camera item exists in resources, not in a reachable code path."))

# =========================================================== 7. Feasibility
h1(story, "7. Feasibility Determination", para(
    "Unlocking is not viable. For the menu item to become a webcam, four independent "
    "gates would all have to open, and three of them are absent from the image rather "
    "than closed: (1) the descriptor provider has no video descriptor set to serve, "
    "(2) the driver's function set builds only vendor, MSC, and composite "
    "configurations, (3) no code anywhere handles video class requests or owns a video "
    "endpoint, and (4) the UI policy layer would need a reachable branch to a mode that "
    "consumes those three missing pieces. Flipping the state byte that sub_2942a reads, "
    "or forcing state 3, changes which UI and storage routines run; it cannot materialize "
    "descriptors, endpoints, or a frame pump. This explicitly confirms and strengthens "
    "the handoff's 'do not patch the resource' guidance with structural evidence."))

h2(story, "7.1 Implementation path", para(
    "Implementing the webcam from scratch is a bounded integration project because "
    "every layer it needs is present and mapped. UVC 1.1 permits video streaming over a "
    "bulk IN endpoint, which sidesteps the controller's apparently bulk-only endpoint "
    "configuration in Table 4-1 and keeps the host side driverless on modern operating "
    "systems. The work decomposes into seven items, listed with the concrete integration "
    "points this pass identified."))

make_table(story,
    ["Item", "Work", "Integration point (verified)"],
    [
        ["W1", "Author UVC 1.1 descriptor set: device, config, VC/VS interfaces, MJPEG "
               "format/frame, bulk IN endpoint (EP1 or EP3 IN, 64 B packets)", "serve as a new static template beside kern.bin 0x42E00-0x42F68; extend the type-2 provider at 0x04015FE4"],
        ["W2", "EP0 class-request handling: SET_CUR/GET_CUR on probe and commit "
               "controls (34-byte UVC 1.1 wire structures; 26-byte legacy "
               "inputs accepted - see Section 10)", "init region control-transfer path; state block at 0x042CF1BC"],
        ["W3", "Driver function registration for the video function (endpoint claim, "
               "alternate-setting 0)", "endpoint registry at 0x042CC71C; six config slots 0x042D1740-0x042D1828"],
        ["W4", "Frame pump: borrow one IMG buffer per frame under IMG_GET_FRAME_MUTEX, "
               "run the hardware JPEG encoder (jpg_enc wrapper), packetize with UVC "
               "payload headers, submit to bulk IN", "IMG mutex handles at 0x042CCFB8; capture callback semaphore; MJPG_ENC path"],
        ["W5", "Mode plumbing: a service message identifier and mode value that selects "
               "the video function", "message table at kernel 0xF320; mode probes 0x400EB48/68/74"],
        ["W6", "Container rebuild: re-emit modified CAPN entries (LZMA 0x5A) and COLB/DRPS "
               "structures with correct sizes", "unpacker tooling from this pass provides the reader; the writer must still be built and validated"],
        ["W7", "Validation: FDL2 RAM-load execution, USB enumeration capture, streaming "
               "soak test, then a sacrificial device before any flash", "boot ROM download mode 1782:4D00 (independent of flash content)"],
    ],
    [0.08, 0.50, 0.42],
    caption="Table 7-1. Implementation work items with verified integration points.")

story.append(para(
    "Effort concentrates in W4 and W6. The frame pump must respect the buffer-ownership "
    "rules recovered in Section 6 and survive the timing of the capture callback, which "
    "is ordinary embedded-systems work but requires on-hardware iteration. The container "
    "writer (W6) must reproduce the CAPN entry table, the LZMA 0x5A streams, and the "
    "COLB size arithmetic exactly; until it exists and round-trips against the dumps, "
    "no image produced by any route should be considered flashable. W1-W3 and W5 are "
    "small, well-specified patches with named anchor addresses."))

h2(story, "7.2 Recoverability and safety posture", para(
    "The modification is recoverable by construction: the SC6531E boot ROM enters "
    "download mode on the 1782:4D00 identity regardless of the user firmware's "
    "integrity, so a failed experiment can always be re-flashed or reverted from the "
    "two verified dumps. The safe sequence is unchanged from the handoff and is now "
    "backed by more evidence: build against the verified extraction, validate by "
    "RAM-loading through FDL2 (no flash write), enumerate and stream on a bench setup, "
    "then flash only a sacrificial device, and never write NV regions. This report "
    "produces no image; per the standing instruction, nothing here constitutes a "
    "working or flashable firmware until W1-W7 are completed and validated."))

# =========================================================== 8. Facts
h1(story, "8. Proven Facts, Hypotheses, and Open Questions", para(
    "The distinction between proven facts and hypotheses is maintained strictly. A fact "
    "below is a statement re-derived from the dumps in this pass with the cited artifact; "
    "a hypothesis is a plausible reading that this pass supports but cannot prove "
    "statically; an open question marks where future evidence would change conclusions."))

h2(story, "8.1 Proven facts")
bullets(story, [
    "Both dumps match the handoff SHA-256 values; they differ only at 0x3B7FFC and in "
    "the 0x3C0000-0x3FFFFF tail (provenance: 01/03 scripts, byte compare).",
    "All compressed regions are accounted for; the five decompression runs reproduce the "
    "prior extraction byte-for-byte (Table 3-2).",
    "The kernel loads at 0x04000000 and the USB driver region at 0x042C9D10; the kernel "
    "delegates USB work through the table at 0xF320 and pointers into the init region.",
    "The descriptor provider serves exactly four PID identities and vendor/MSC "
    "configurations; the endpoint set is EP0 control plus EP1-EP4 bulk (Table 4-1).",
    "No UVC descriptor chain, no video-class interface, no bcdUVC, no isochronous "
    "endpoint, and no 1782:4D04 identity exists anywhere in the container (Table 5-1).",
    "The camera pipeline from sensor through hardware JPEG to MJPG_ENC and the MP4 "
    "recorder is present, with mutex/semaphore ownership and entry attribution (Table 6-1).",
    "The 'PC Camera' menu item is a resource in rsrc entry 187; the denial strings live "
    "in entry 95; neither connects to a video transport.",
])

h2(story, "8.2 Working hypotheses")
bullets(story, [
    "The USB application menu on the retail build omits PC Camera because a product "
    "feature flag suppresses it; this matches the live observation but the flag's "
    "storage bit has not been located in NV.",
    "The six runtime configuration buffers in the init region mirror a 'current USB "
    "function' design; which slot serves charging-only mode is inferred from the "
    "composite templates but not observed at runtime.",
    "Bulk-endpoint throughput (USB 1.1 full-speed, 64-byte packets) limits a UVC build "
    "to roughly 1 MiB/s practical, adequate for QVGA/VGA MJPEG at reduced frame rates; "
    "this is an engineering estimate, not a measured figure.",
])

h2(story, "8.3 Open questions")
bullets(story, [
    "The user image's runtime load base and relocation mechanics were not fully "
    "recovered; internal references are stored image-relative and analysis proceeds in "
    "image-relative space. This does not affect any conclusion but would sharpen future "
    "cross-image tracing.",
    "The memory map tables reference windows beyond the 4 MiB dump (an 0x08000000 "
    "window mapped from 0x43CB000, and user-code pointers into 0x0811xxxx). If the "
    "device flash exceeds 4 MiB, a supplementary read of the remaining banks would close "
    "the audit completely; the DSP-side encoder code may live there.",
    "The exact PID used by charging-only mode on the live device is undocumented in the "
    "dumps; a live enumeration capture in that mode would settle it.",
])

# =========================================================== 9. Deliverables
h1(story, "9. Deliverables Inventory", para(
    "This pass ships six read-only analysis scripts plus the reference-decoder-based "
    "unpacker, their findings JSON, and the independently re-decompressed regions with "
    "provenance manifests. Every script runs entirely from file reads and writes only "
    "to its own output paths; the firmware dumps were never modified. The scripts are "
    "re-runnable end to end and reproduce every table in this report."))

make_table(story,
    ["Deliverable", "Purpose"],
    [
        ["01_verify_dump.py", "Hash, container-magic, init-table, and two-dump diff verification"],
        ["02_unpack_regions.c / binary", "Verbatim reference decoder (lzdec2/3, Spreadtrum LZMA) + DRPS/COLB/CAPN parser"],
        ["03_region_map.py", "Full 4 MiB coverage map, provenance audit, entry manifests summary"],
        ["04_usb_uvc_sweep.py", "Descriptor-structure sweep, PID inventory, string and fourcc search"],
        ["05_usb_service_analysis.py", "USB service table, init-region tables, MMIO constants, ARM disassembly"],
        ["06_camera_path_trace.py", "Camera pipeline artifacts, CAPN attribution, absence re-checks"],
        ["findings/*.json", "Machine-readable results for each step, including corrections"],
        ["decompressed/*", "Re-decompressed regions, entry manifests, SHA-provenance data"],
        ["it5031-webcam-refcode/", "Reference code package v1.1: UVC class layer, SC6531E HAL, "
                                   "board glue, host tests, RAM-load kit, sources audit (Sections 10-12)"],
        ["webcam-refcode-checksums.txt", "SHA-256 manifest of every file in the code package"],
    ],
    [0.34, 0.66], caption="Table 9-1. Deliverables produced by the analysis pass and the code package.")

story.append(para(
    "Suggested next steps, in order: capture live USB enumerations in every available "
    "phone mode to pin down the charging-mode identity; read the flash banks beyond "
    "4 MiB if the hardware allows, to close the memory-map question and locate the "
    "DSP-side encoder code; then run the RAM-load experiments of Section 12, starting "
    "with the E0 recon round-trip and the E1 UVC beacon, which exercise the whole "
    "webcam path without touching flash. Each of these steps is read-only with "
    "respect to the phone's stored firmware except the final, optional "
    "sacrificial-device flash."))

# ============================================ 10. Upstream cross-check
h1(story, "10. Upstream Cross-Verification and Package Corrections", para(
    "After the firmware analysis concluded, every byte-level claim embedded in the "
    "reference code package was cross-checked against the upstream implementations that "
    "both produce and consume UVC descriptors: the Linux kernel's class definitions, the "
    "host-side video driver, and the open-source Spreadtrum flash tooling. The "
    "authoritative source for descriptor layouts is "
    "linux/include/uapi/linux/usb/video.h (github.com/torvalds/linux), whose UVC_DT_* "
    "size macros codify the USB Video Class 1.1 specification. All seven size macros the "
    "package relies on were confirmed byte-for-byte: the video-control header is 12+n "
    "bytes (14 with two collection interfaces), the camera terminal 15+n (18 with three "
    "control bytes), the processing unit 10+n (12), the output terminal 9, the "
    "video-streaming input header 13+np (16), the MJPEG format descriptor 11, and the "
    "MJPEG frame descriptor 26+4n (30 with one discrete interval). The class-specific "
    "subtype codes, the class request codes, the payload-header bit definitions, and the "
    "terminal types all match as well."))

story.append(para(
    "The cross-check also found two deviations, and both were corrected in the package "
    "before this report shipped. The first and materially important one concerns the "
    "Video Probe and Commit controls: the initial package used the 26-byte wire layout, "
    "which is correct only for UVC 1.0 devices. The Linux host driver "
    "(drivers/media/usb/uvc/uvc_video.c) selects the control length by protocol version "
    "- 26 bytes below version 1.1, 34 bytes for a device declaring bcdUVC 1.10, and 48 "
    "bytes for 1.5 - and the kernel's struct definition of the same control is exactly "
    "34 bytes. Since the package's descriptors declare bcdUVC 0x0110, a Linux host "
    "negotiates with 34-byte controls, and the device must answer in kind. The control "
    "engine, its header, and the test suite were reworked to the 34-byte layout (adding "
    "dwClockFrequency, bmFramingInfo, bPreferedVersion, bMinVersion and bMaxVersion) "
    "while still accepting 26-byte legacy inputs, and every test passes again, including "
    "under AddressSanitizer and UBSan. The second correction is cosmetic but "
    "conventional: the clock frequency reported in the video-control header and echoed "
    "in the probe/commit control was raised from 3 MHz to the 48 MHz convention used by "
    "the kernel's UVC gadget and by commodity webcams."))

make_table(story,
    ["Upstream source", "What was verified"],
    [
        ["github.com/torvalds/linux - include/uapi/linux/usb/video.h",
         "All UVC_DT_* descriptor size macros; VC/VS subtype codes; class request codes; "
         "payload header bits (FID 0x01, EOF 0x02, ...); terminal types 0x0101/0x0201; "
         "34-byte probe/commit struct; pointer to the USB-IF Video Class 1.1 spec"],
        ["github.com/torvalds/linux - drivers/media/usb/uvc/uvc_video.c",
         "Host-side probe/commit wire length selection: 26 bytes for UVC 1.0, 34 bytes "
         "for bcdUVC 1.1, 48 bytes for 1.5 - the basis of the package correction"],
        ["github.com/ilyakurdyukov/spreadtrum_flash (spd_dump)",
         "SC6531E support; FDL1 load address 0x40004000; second-stage slot 0x14000000; "
         "boot identity 1782:4d00 appearing briefly then charging mode; battery-less "
         "USB boot for SC6531E; udev rule; full command list (read-safe subset used)"],
        ["git.ideasonboard.org/uvc-gadget (mirror: gitlab.freedesktop.org/camera/uvc-gadget)",
         "Userspace gadget reference for MJPEG streaming behavior (FID/EOF/ZLP); "
         "cited by kernel commit messages"],
        ["github.com/ilyakurdyukov/fpdoom (fpdoom/usbio.c, init_sc6531e.h)",
         "The complete SC6531E USB device controller register file, PROVEN ON SILICON "
         "in the FDL handoff context: controller base 0x90000000 in that context, "
         "EP0 setup regs 0x5c/0x60/0x64 (bit 8 = SETUP_TRANS_END), bulk EP2/EP3 "
         "blocks 0x100-0x114 / 0x140-0x154 (bit 9 = TRANSFER_END), FIFO windows "
         "0x80000..0x80010 (big-endian words), MPS ctrl bits 12-20, transfer size "
         "bits 0-16, TX trigger bit 27, OUT re-arm bit 28, enable bit 25; platform "
         "init: CPU 208 MHz, ADI regs, SRAM 0x20000000"],
        ["lore.barebox.org - barebox RFC series for SC6531E (Antony Pavlov, 2023)",
         "Independently redistributes the same usbio.c (SPDX GPL-2.0-only) and "
         "confirms the SC6531E core is ARM926EJ-S; the port ran barebox on an "
         "SC6531E phone with USB as the only console - second proof of the map"],
        ["USB-IF document library (usb.org/documents)",
         "USB Video Class 1.1 specification (zip cited by the kernel header); USB 2.0 "
         "bulk short-packet and ZLP rules used by the frame pump"],
        ["github.com/ilyakurdyukov/fpdoom (project itself)",
         "Existence proof that custom native C payloads run on SC6530/SC6531/SC6531E "
         "feature phones and are loaded over USB into RAM without flash writes - "
         "the exact experiment class of Section 12"],
    ],
    [0.40, 0.60], caption="Table 10-1. Upstream GitHub/web sources and the claims each one anchors.",
    mono_cols=(0,))

story.append(para(
    "The audit trail, including which claims each source anchors and what changed as a "
    "result, is shipped inside the package as SOURCES.md so the next developer can "
    "re-run the same cross-check without re-deriving it. Nothing else in the package "
    "depends on unverifiable sources: the firmware-side facts remain anchored to the "
    "dumps (anchors A1-A12), and the host-side facts to the kernel sources above."))

# ============================================ 11. Reference package
h1(story, "11. Reference Code Package v1.1", para(
    "The deliverable that turns this analysis into an implementable project is the "
    "it5031-webcam-refcode package. It contains a complete, host-tested UVC 1.1 "
    "function layer written against the exact integration points of Sections 4-7, a "
    "register-level HAL skeleton for the SC6531E USB device controller, a board glue "
    "file that names every verified anchor, a host self-test suite, and the RAM-load "
    "experiment kit of Section 12. The class layer is portable C99 with no dynamic "
    "allocation and no busy-waiting: the HAL contract is asynchronous, because the "
    "device will run under the phone's RTOS where a poll loop inside a submit call is "
    "unsafe. The package is deliberately honest about what is proven: the descriptor "
    "bytes, control engine and frame pump are validated by tests on the PC; nothing has "
    "run on the phone itself."))

make_table(story,
    ["Directory", "Contents"],
    [
        ["uvc/", "Descriptor set (161-byte configuration: IAD + VC + VS alt0/alt1 + bulk "
                 "IN EP1 + strings), EP0 class-request engine (34-byte probe/commit, "
                 "legacy 26 accepted), MJPEG frame pump (12-byte payload headers, FID/EOF "
                 "toggle, ZLP after exact-multiple frames, interval pacing)"],
        ["hal/", "Async USB HAL contract + SC6531E register layer, SOURCED from the "
                 "fpdoom/barebox usbio.c register file (silicon-proven in the FDL "
                 "context; GPL-2.0-only with attribution). Two unknowns remain for "
                 "E1: the EP0 STALL bit and status-stage bits"],
        ["board/", "it5031_glue.c wiring plan: which anchor each work item W1-W5 attaches "
                   "to, and the SDK symbols the integrator must bind"],
        ["host_test/", "Three self-test suites (descriptors, control negotiation, stream "
                       "packetization) against a recording fake HAL and deterministic "
                       "synthetic camera; make run -> ALL TESTS PASSED, clean under "
                       "ASan/UBSan"],
        ["ram_load/", "Experiment kit: RAM-LOAD-RUNBOOK.md, uvc_beacon.c payload, "
                      "ARM926 build harness (startup.S, linker script, freestanding "
                      "libc, beacon.mk), the BUILT uvc_beacon.bin (9,616 bytes, "
                      "SHA-256 0d1af66e...), generated testframe.h (a real 3.8 KB "
                      "JPEG the host can decode), PC-side host_validate.sh"],
        ["tools/ + SOURCES.md", "verify_anchors.py (read-only re-verification of A1-A12 "
                                "against the immutable dumps), make_test_jpeg.py, and the "
                                "upstream cross-check audit trail"],
    ],
    [0.16, 0.84], caption="Table 11-1. Reference package layout (v1.1, 2026-12-18).",
    mono_cols=(0,))

story.append(para(
    "Two identity decisions deserve explanation. The beacon and the eventual firmware "
    "function use VID 0x1782 with a placeholder PID 0x4D80, because that value appears "
    "nowhere in the 4 MiB dump and cannot collide with any shipped function (4D00 boot, "
    "3D00 alternate boot, 3D02 virtual COM, 4D01 U-Disk). The legacy camera PID 0x4D04 "
    "is deliberately not the default: it would match an old Windows driver listing, "
    "which is useful on Win7-era hosts, but modern operating systems need no driver at "
    "all for a compliant UVC device, so the clean placeholder is safer until the "
    "identity question is settled against real hosts. Changing either value is a "
    "one-line edit in uvc/uvc_desc.h; the descriptors and tests recompute automatically."))

story.append(para(
    "The beacon (ram_load/uvc_beacon.c) is the package's answer to the highest-risk "
    "unknown: the SC6531E UDC register map. It is no longer a guess - the map comes "
    "from fpdoom's usbio.c, USB device code that ran on SC6531E phones in exactly "
    "this context, redistributed verbatim in a barebox RFC patch (Section 10). The "
    "beacon was cross-compiled for the chip's ARM926EJ-S core into uvc_beacon.bin "
    "(9,616 bytes, startup vectors at the FDL2 slot 0x14000000, the 3.8 KB test JPEG "
    "embedded). It initializes the controller in the FDL bus window 0x90000000, "
    "installs the UVC descriptors, and streams the test JPEG in a loop the moment a "
    "host commits; its success criteria are checked by host_validate.sh on the PC. "
    "If anything is wrong, the failure mode is a non-enumerating RAM payload - and a "
    "RAM payload can be fixed and re-run indefinitely without ever touching flash."))

# ============================================ 12. RAM-load plan
h1(story, "12. RAM-Load Experiment Plan", para(
    "The first execution of any new code on the phone happens in RAM, through the boot "
    "ROM download mode, with zero flash writes. The mechanism is the same one that "
    "produced the two verified dumps: the boot ROM presents the identity 1782:4D00 "
    "(independently confirmed by the firmware's own boot descriptor, anchor A9, and by "
    "the upstream tool documentation), and the spd_dump tool's fdl command loads an "
    "image into phone RAM at a given address and executes it there. FDL1 for the "
    "SC6531E loads at 0x40004000; the second stage loads at 0x14000000, the slot the "
    "original firmware's own FDL2 occupies. The experiments below simply replace that "
    "second stage in RAM - the flash, and everything stored in it, remain untouched "
    "throughout. Recovery from any failure is mechanical: unplug, remove the battery, "
    "re-enter download mode. The boot ROM path is independent of flash content, which "
    "is what makes the whole ladder non-destructive by construction."))

make_table(story,
    ["Identity", "Meaning", "Source"],
    [
        ["1782:4D00", "Boot ROM / FDL download mode - the entry point for every experiment", "A9 (ps.bin 0x81024) + upstream docs"],
        ["1782:4D01", "U-Disk (mass storage), the only shipped user function", "A10 (ps.bin 0x89D9C)"],
        ["1782:4D80", "Placeholder PID of the beacon / future webcam function - collision-free in this dump", "verified absence sweep"],
        ["1782:4D04", "Legacy 'SPRD camera' Windows driver listing; not present anywhere in the firmware", "driver listings only"],
    ],
    [0.14, 0.56, 0.30], caption="Table 12-1. USB identities involved in the experiment plan.",
    mono_cols=(0,))

story.append(para(
    "The ladder has two rungs before any firmware integration. E0 (recon round-trip) "
    "re-proves the load path with the phone's own FDL2: load FDL1 and FDL2, list the "
    "partition table, read the first 4 MiB back, and compare the SHA-256 against the "
    "verified dump - it must be byte-identical. E1 (UVC beacon) then loads the "
    "pre-built uvc_beacon.bin (rebuild with `make -f ram_load/beacon.mk`) as the "
    "second stage and hands the phone's USB port over to the new code: the beacon "
    "re-initializes the controller with the UVC descriptors, spd_dump predictably "
    "loses the device (that disconnect is the expected success signal), and the PC now "
    "enumerates 1782:4D80 as a webcam. host_validate.sh then checks the four "
    "acceptance criteria in order: presence in lsusb, a descriptor dump showing bcdUVC "
    "1.10 with class 0x0E interfaces and a bulk IN endpoint 0x83, uvcvideo binding with "
    "a /dev/video node, and a 30-frame capture that decodes to the checkerboard test "
    "pattern. A usbmon capture around the load attempt provides the wire-level evidence "
    "for any stage that fails."))

story.append(para(
    "Failure in E1 is a planned, safe outcome with high information value: the runbook's "
    "triage table maps each symptom (no enumeration, wrong descriptors, no frames, "
    "decode errors) to its first diagnostic step, and the two one-line variables most "
    "likely to need tuning - the controller bus window (0x90000000 vs 0x20A00000) and "
    "the interrupt-controller gate - are build flags. What E1 cannot be is destructive - "
    "a bad payload simply does not enumerate, and the phone re-enters download mode "
    "unchanged. The runbook keeps an explicit fact-versus-assumption ledger: verified "
    "upstream or silicon-proven are the 4D00 identity, the FDL load addresses, the "
    "RAM-execution mechanism, battery-less USB boot, and the UDC register file; still "
    "assumed until E1 runs are this shell's FDL-context bus window, the interrupt-gate "
    "address, the boot key, and the second-stage file name."))

story.append(para(
    "Only after E1 passes repeatedly does the ladder continue into the firmware "
    "proper: hook the EP0 class dispatch (W2), claim the endpoint (W3), wire the camera "
    "frame path (W4), add the mode plumbing (W5), and pass the container-writer gate "
    "(W6) whose byte-exact round-trip against both dumps is the precondition for "
    "considering any image flashable. Flash enters the plan - on a sacrificial device, "
    "with a verified readback backup - only after the full W7 soak test succeeds from "
    "RAM. This ordering keeps every risk reversible: at no point does an unproven build "
    "get the opportunity to write the phone's storage."))

# ---------------------------------------------------------------- build
out = "/home/z/my-project/work/report_body.pdf"
doc = TocDocTemplate(out, pagesize=A4,
                     leftMargin=MARGIN, rightMargin=MARGIN,
                     topMargin=MARGIN, bottomMargin=MARGIN,
                     title=DOC_TITLE, author="Z.ai", creator="Z.ai",
                     subject="Read-only firmware reverse-engineering feasibility report")
doc.multiBuild(story, onFirstPage=page_decorator, onLaterPages=page_decorator)
print("body pages:", doc.page, "body starts at page:", doc.body_start_page)
print("OK:", out)
