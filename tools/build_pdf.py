#!/usr/bin/env python3
"""Build the German architecture report from the versioned Markdown sources.

Requirements: Python 3, ReportLab, DejaVu fonts (override via SIMCELL_FONT_DIR).
The supported Markdown subset is intentionally small and used by these docs.
"""
from __future__ import annotations

import argparse
import math
import os
import re
from pathlib import Path
from xml.sax.saxutils import escape, quoteattr

from reportlab.graphics.shapes import Drawing, Line, Polygon, Rect, String
from reportlab.lib import colors
from reportlab.lib.enums import TA_CENTER, TA_LEFT
from reportlab.lib.pagesizes import A4
from reportlab.lib.styles import ParagraphStyle, getSampleStyleSheet
from reportlab.lib.units import mm
from reportlab.pdfbase import pdfmetrics
from reportlab.pdfbase.ttfonts import TTFont
from reportlab.platypus import (
    BaseDocTemplate, CondPageBreak, Frame, LongTable, PageBreak, PageTemplate,
    Paragraph, Preformatted, Spacer, Table, TableStyle,
)
from reportlab.platypus.tableofcontents import TableOfContents

ROOT = Path(__file__).resolve().parents[1]
FILES = [
    "docs/ARCHITECTURE.md", "docs/COUPLING.md", "docs/LIBRARY_EVALUATION.md",
    "docs/RABBITMQ.md", "docs/CONCENTRATION_KERNEL.md", "docs/CONCENTRATION_BACKLOG.md",
    "docs/PERFORMANCE.md", "docs/ROADMAP.md",
    "docs/adr/0001-kernel-and-distribution.md", "docs/SOURCES.md",
]
INK = colors.HexColor("#172e3c")
TEAL = colors.HexColor("#007b80")
PALE = colors.HexColor("#eaf5f4")
GRAY = colors.HexColor("#5c6f79")
WIDTH = A4[0] - 38 * mm


def register_fonts():
    folder = Path(os.environ.get("SIMCELL_FONT_DIR", "/usr/share/fonts/truetype/dejavu"))
    for name, filename in [
        ("DejaVu", "DejaVuSans.ttf"), ("DejaVu-Bold", "DejaVuSans-Bold.ttf"),
        ("DejaVu-Oblique", "DejaVuSans-Oblique.ttf"),
        ("DejaVuMono", "DejaVuSansMono.ttf"),
    ]:
        pdfmetrics.registerFont(TTFont(name, str(folder / filename)))
    pdfmetrics.registerFontFamily("DejaVu", normal="DejaVu", bold="DejaVu-Bold", italic="DejaVu-Oblique")


def inline(value: str) -> str:
    # Only explicit links in our Markdown are interpreted; escape all other text.
    tokens = {}
    def reserve(markup):
        key = f"ZZINLINE{len(tokens)}ZZ"
        tokens[key] = markup
        return key
    value = re.sub(r"`([^`]+)`", lambda m: reserve(
        '<font name="DejaVuMono" size="8.1">' + escape(m.group(1)) + '</font>'), value)
    def link(match):
        label, target = match.group(1), match.group(2)
        if not target.startswith(("http://", "https://")):
            target = "https://github.com/CodingFritjof/SimCell/blob/main/docs/" + target
        return reserve('<link href=' + quoteattr(target) + ' color="#007b80">' + escape(label) + '</link>')
    value = re.sub(r"\[([^\]]+)\]\(([^)]+)\)", link, value)
    value = escape(value)
    value = re.sub(r"\*\*(.+?)\*\*", r"<b>\1</b>", value)
    for key, markup in tokens.items():
        value = value.replace(key, markup)
    return value


def styles():
    base = getSampleStyleSheet()
    custom = {}
    options = dict(fontName="DejaVu", textColor=INK)
    custom["body"] = ParagraphStyle("body", **options, fontSize=9.3, leading=13.8, spaceAfter=7.5)
    custom["h1"] = ParagraphStyle("h1", **{**options, "fontName": "DejaVu-Bold"}, fontSize=19, leading=24, spaceAfter=15, keepWithNext=True)
    custom["h2"] = ParagraphStyle("h2", **{**options, "fontName": "DejaVu-Bold"}, fontSize=11.4, leading=16, spaceBefore=12, spaceAfter=7, keepWithNext=True)
    custom["list"] = ParagraphStyle("list", parent=custom["body"], leftIndent=13, firstLineIndent=-10, spaceAfter=5)
    custom["cell"] = ParagraphStyle("cell", parent=custom["body"], fontSize=7.8, leading=11, spaceAfter=0)
    custom["headcell"] = ParagraphStyle("headcell", parent=custom["cell"], fontName="DejaVu-Bold", textColor=colors.white)
    custom["small"] = ParagraphStyle("small", parent=custom["body"], fontSize=8.2, leading=12, textColor=GRAY)
    custom["code"] = ParagraphStyle("code", fontName="DejaVuMono", fontSize=7.4, leading=10.8, textColor=INK, backColor=colors.HexColor("#f3f6f8"), borderPadding=7, spaceAfter=10)
    custom["cover"] = ParagraphStyle("cover", parent=custom["h1"], fontSize=40, leading=48)
    custom["subtitle"] = ParagraphStyle("subtitle", parent=custom["body"], fontSize=19, leading=27)
    return custom


def diagram(distribution: bool) -> Drawing:
    if distribution:
        drawing = Drawing(WIDTH, 280)
        nodes = {
            "submit": (77, 242, "CLI / Experimentmanager"),
            "jobs": (239, 242, "RabbitMQ: Aufträge"),
            "pool": (401, 242, "Worker-Pool"),
            "native": (401, 167, "Gekoppelter Kern"),
            "events": (239, 167, "Status / Ergebnisse"),
            "recorder": (77, 92, "Ergebnisschreiber"),
            "gateway": (280, 92, "Anzeige-Gateway"),
            "browser": (401, 25, "Webanzeige"),
        }
        edges = [("submit", "jobs", False), ("jobs", "pool", False), ("pool", "native", False),
                 ("native", "events", False), ("events", "recorder", False),
                 ("events", "gateway", False), ("gateway", "browser", False)]
        box_w = 141
    else:
        drawing = Drawing(WIDTH, 290)
        nodes = {
            "input": (239, 265, "Modell vorbereiten"),
            "runtime": (239, 210, "Runtime / Scheduler"),
            "pn": (100, 150, "Petri-Netz-Kernel"),
            "ls": (378, 150, "Parametrisches L-System"),
            "state": (239, 90, "Zustand / Kopplung"),
            "spatial": (100, 30, "Diffusion / Transport"),
            "output": (378, 30, "Messwerte / Zustandsbilder"),
        }
        edges = [("input", "runtime", False), ("runtime", "pn", False), ("runtime", "ls", False),
                 ("pn", "state", True), ("ls", "state", True), ("state", "spatial", True),
                 ("state", "output", False)]
        box_w = 176
    box_h = 31
    def arrow(source, target):
        sx, sy, _ = nodes[source]
        tx, ty, _ = nodes[target]
        dx, dy = tx - sx, ty - sy
        scale = min((box_w / 2) / max(abs(dx), 1e-6), (box_h / 2) / max(abs(dy), 1e-6))
        scale2 = scale
        x1, y1 = sx + dx * scale, sy + dy * scale
        x2, y2 = tx - dx * scale2, ty - dy * scale2
        drawing.add(Line(x1, y1, x2, y2, strokeColor=TEAL, strokeWidth=1.0))
        theta = math.atan2(y2 - y1, x2 - x1)
        a = 5
        points = [x2, y2,
                  x2 - a * math.cos(theta - .45), y2 - a * math.sin(theta - .45),
                  x2 - a * math.cos(theta + .45), y2 - a * math.sin(theta + .45)]
        drawing.add(Polygon(points, fillColor=TEAL, strokeColor=TEAL))
    for src, dst, both in edges:
        arrow(src, dst)
        if both:
            arrow(dst, src)
    for key, (x, y, label) in nodes.items():
        drawing.add(Rect(x - box_w / 2, y - box_h / 2, box_w, box_h,
                         rx=5, ry=5, fillColor=PALE, strokeColor=TEAL, strokeWidth=.7))
        drawing.add(String(x, y - 3, label, textAnchor="middle", fontName="DejaVu-Bold", fontSize=7.7, fillColor=INK))
    return drawing


class Report(BaseDocTemplate):
    def __init__(self, filename):
        super().__init__(str(filename), pagesize=A4, leftMargin=19 * mm, rightMargin=19 * mm,
                         topMargin=20 * mm, bottomMargin=19 * mm,
                         title="SimCell - Architektur und Performance", author="SimCell Projekt",
                         subject="Eigenständiger Simulationskern, Petri-Netze, L-Systeme und RabbitMQ")
        frame = Frame(self.leftMargin, self.bottomMargin, self.width, self.height, id="main", leftPadding=0, rightPadding=0, topPadding=0, bottomPadding=0)
        self.addPageTemplates(PageTemplate(id="all", frames=[frame], onPage=self.page_header))
        self.heading_counter = 0

    def beforeDocument(self):
        self.heading_counter = 0

    def afterFlowable(self, flowable):
        if isinstance(flowable, Paragraph) and flowable.style.name == "h1" and flowable.getPlainText() != "Inhalt":
            title = flowable.getPlainText()
            key = f"chapter-{self.heading_counter}"
            self.heading_counter += 1
            self.canv.bookmarkPage(key)
            self.canv.addOutlineEntry(title, key, level=0)
            self.notify("TOCEntry", (0, title, self.page, key))

    @staticmethod
    def page_header(canvas, doc):
        canvas.saveState()
        canvas.setStrokeColor(TEAL)
        canvas.setLineWidth(.7)
        canvas.line(19 * mm, A4[1] - 13 * mm, A4[0] - 19 * mm, A4[1] - 13 * mm)
        canvas.setFont("DejaVu-Bold", 7.2)
        canvas.setFillColor(TEAL)
        canvas.drawString(19 * mm, A4[1] - 10.5 * mm, "SIMCELL")
        canvas.setFillColor(GRAY)
        canvas.setFont("DejaVu", 7)
        canvas.drawRightString(A4[0] - 19 * mm, A4[1] - 10.5 * mm, "Architektur und Performance | 02.12.2026")
        canvas.drawString(19 * mm, 10 * mm, "Version 1.0 | Entwurf und dokumentierte Orientierungswerte")
        canvas.drawRightString(A4[0] - 19 * mm, 10 * mm, str(doc.page))
        canvas.restoreState()


def markdown_blocks(text, st):
    lines = text.splitlines()
    result = []
    i = 0
    while i < len(lines):
        line = lines[i]
        if not line.strip():
            i += 1
            continue
        if line.startswith("```"):
            language = line[3:].strip()
            code = []
            i += 1
            while i < len(lines) and not lines[i].startswith("```"):
                code.append(lines[i]); i += 1
            if language == "mermaid":
                result.extend([diagram("Submit[" in "\n".join(code)), Spacer(1, 10)])
            else:
                result.append(Preformatted("\n".join(code), st["code"]))
            i += 1
            continue
        if line.startswith("# "):
            result.append(Paragraph(inline(line[2:]), st["h1"]))
            i += 1
            continue
        if line.startswith("## "):
            result.append(Paragraph(inline(line[3:]), st["h2"]))
            i += 1
            continue
        if line.startswith("|"):
            raw = []
            while i < len(lines) and lines[i].startswith("|"):
                row = [v.strip() for v in lines[i].strip().strip("|").split("|")]
                if not all(re.fullmatch(r":?-+:?", v) for v in row):
                    raw.append(row)
                i += 1
            n = len(raw[0])
            ratios = {2: [.28, .72], 3: [.22, .38, .40], 4: [.22, .26, .27, .25],
                      5: [.14, .215, .215, .215, .215]}[n]
            data = [[Paragraph(inline(c), st["headcell"] if row_id == 0 else st["cell"])
                     for c in row] for row_id, row in enumerate(raw)]
            table = LongTable(data, colWidths=[WIDTH * r for r in ratios], repeatRows=1, hAlign="LEFT")
            table.setStyle(TableStyle([
                ("BACKGROUND", (0, 0), (-1, 0), TEAL),
                ("VALIGN", (0, 0), (-1, -1), "TOP"),
                ("ROWBACKGROUNDS", (0, 1), (-1, -1), [colors.white, colors.HexColor("#f3f7f8")]),
                ("LEFTPADDING", (0, 0), (-1, -1), 6), ("RIGHTPADDING", (0, 0), (-1, -1), 6),
                ("TOPPADDING", (0, 0), (-1, -1), 6), ("BOTTOMPADDING", (0, 0), (-1, -1), 6),
                ("LINEBELOW", (0, 0), (-1, 0), .6, TEAL),
                ("LINEBELOW", (0, -1), (-1, -1), .5, colors.HexColor("#c7d9de")),
            ]))
            result.extend([table, Spacer(1, 10)])
            continue
        marker = re.match(r"^(- |\d+\. )(.*)", line)
        if marker:
            bullet = "-" if marker.group(1).startswith("-") else marker.group(1).strip()
            result.append(Paragraph(escape(bullet) + " " + inline(marker.group(2)), st["list"]))
            i += 1
            continue
        paragraph = [line]
        i += 1
        while i < len(lines) and lines[i].strip() and not re.match(r"^(#|\||```|- |\d+\. )", lines[i]):
            paragraph.append(lines[i]); i += 1
        result.append(Paragraph(inline(" ".join(paragraph)), st["body"]))
    return result


def build(output):
    register_fonts()
    st = styles()
    output.parent.mkdir(parents=True, exist_ok=True)
    story = [Spacer(1, 28 * mm), Paragraph("SimCell", st["cover"]),
             Paragraph("Architektur und Performance", st["subtitle"]), Spacer(1, 8 * mm),
             Paragraph("Petri-Netze, parametrische L-Systeme und räumliche Rückkopplung", st["subtitle"]),
             Spacer(1, 12 * mm)]
    callout = Table([[Paragraph("<b>Der Kern simuliert. Das Web beobachtet.</b><br/>"
                               "RabbitMQ verteilt Aufträge und Ergebnisse. Eng gekoppelte Modelle teilen Zustand und Zeit innerhalb eines Workers.", st["body"])]], colWidths=[WIDTH])
    callout.setStyle(TableStyle([("BACKGROUND", (0, 0), (-1, -1), PALE),
                                ("BOX", (0, 0), (-1, -1), .7, TEAL),
                                ("LEFTPADDING", (0, 0), (-1, -1), 14), ("RIGHTPADDING", (0, 0), (-1, -1), 14),
                                ("TOPPADDING", (0, 0), (-1, -1), 14), ("BOTTOMPADDING", (0, 0), (-1, -1), 10)]))
    story.extend([callout, Spacer(1, 13 * mm),
                  Paragraph("Version 1.1 | 2. Dezember 2026", st["body"]),
                  Paragraph("Recherche in zwei Prüfrunden, Architekturvorschlag und ein lokaler Orientierungsbenchmark. Die externen Engines wurden nicht vergleichend gemessen.", st["small"]),
                  Paragraph('<link href="https://github.com/CodingFritjof/SimCell" color="#007b80">github.com/CodingFritjof/SimCell</link>', st["small"]),
                  PageBreak(), Paragraph("Inhalt", st["h1"])])
    toc = TableOfContents()
    toc.levelStyles = [ParagraphStyle("toc", fontName="DejaVu", fontSize=10.2, leading=17, textColor=INK, spaceBefore=8)]
    story.extend([toc, Spacer(1, 15 * mm), Paragraph("Lesefassung der versionierten Markdown-Dokumentation. Quellen und Grenzen der Messungen sind Teil des Dokuments. Der Quellcode des Mikrobenchmarks und seine Rohdaten befinden sich im Repository.", st["small"])])
    for index, filename in enumerate(FILES):
        if index == 0:
            story.append(PageBreak())
        else:
            story.extend([CondPageBreak(255), Spacer(1, 20)])
        story.extend(markdown_blocks((ROOT / filename).read_text(encoding="utf-8"), st))
    Report(output).multiBuild(story)
    print(output)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--output", type=Path, default=ROOT / "docs/SimCell_Architektur_Performance.pdf")
    build(parser.parse_args().output.resolve())
