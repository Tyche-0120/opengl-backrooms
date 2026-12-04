"""Convert actual OpenGL captures to PNG and render the Chinese project report.

Documentation tooling only; Pillow/ReportLab are not runtime dependencies.
"""
from pathlib import Path
import re
from PIL import Image as PILImage
from reportlab.pdfbase import pdfmetrics
from reportlab.pdfbase.ttfonts import TTFont
from reportlab.lib import colors
from reportlab.lib.enums import TA_LEFT
from reportlab.lib.pagesizes import A4
from reportlab.lib.styles import ParagraphStyle
from reportlab.platypus import (
    SimpleDocTemplate, Paragraph, Spacer, Image, Table, TableStyle, PageBreak,
    KeepTogether,
)

ROOT = Path(__file__).resolve().parents[1]
DOCS = ROOT / 'docs'
for path in (DOCS / 'screenshots').glob('*.ppm'):
    with PILImage.open(path) as image:
        image.save(path.with_suffix('.png'))

font_dir = Path('C:/Windows/Fonts')
pdfmetrics.registerFont(TTFont('YaHei', str(font_dir / 'msyh.ttc'), subfontIndex=0))
pdfmetrics.registerFont(TTFont('YaHeiBold', str(font_dir / 'msyhbd.ttc'), subfontIndex=0))
pdfmetrics.registerFontFamily('YaHei', normal='YaHei', bold='YaHeiBold')
styles = {
    'title': ParagraphStyle('Title', fontName='YaHeiBold', fontSize=23, leading=32,
                            spaceAfter=13, textColor=colors.black),
    'h2': ParagraphStyle('Heading2', fontName='YaHeiBold', fontSize=14, leading=21,
                         spaceBefore=12, spaceAfter=7, keepWithNext=True),
    'body': ParagraphStyle('Body', fontName='YaHei', fontSize=9.4, leading=15.2,
                           spaceAfter=7, wordWrap='CJK', alignment=TA_LEFT),
    'table': ParagraphStyle('TableText', fontName='YaHei', fontSize=8.5, leading=13,
                            wordWrap='CJK', textColor=colors.HexColor('#222222')),
    'caption': ParagraphStyle('Caption', fontName='YaHei', fontSize=9.2, leading=14.3,
                              spaceBefore=5, spaceAfter=12, wordWrap='CJK'),
}

def paragraph(text, style='body'):
    text = text.replace('&', '&amp;').replace('<', '&lt;').replace('>', '&gt;')
    text = re.sub(r'`([^`]+)`', r'\1', text)
    return Paragraph(text, styles[style])

story = []
lines = (DOCS / '项目说明.md').read_text(encoding='utf-8').splitlines()
i = 0
while i < len(lines):
    line = lines[i].strip()
    i += 1
    if not line:
        continue
    if line == '<!-- pagebreak -->':
        story.append(PageBreak())
    elif line.startswith('# '):
        story.append(paragraph(line[2:], 'title'))
    elif line.startswith('## '):
        story.append(paragraph(line[3:], 'h2'))
    elif line.startswith('!['):
        match = re.match(r'!\[(.*?)\]\((.*?)\)', line)
        path = DOCS / match.group(2)
        with PILImage.open(path) as image:
            width, height = image.size
        picture = Image(str(path), width=473, height=473 * height / width)
        picture.hAlign = 'LEFT'
        # Keep the screenshot and its explanatory caption together.
        while i < len(lines) and not lines[i].strip():
            i += 1
        caption = ''
        if i < len(lines) and not lines[i].startswith(('#', '![', '<!--')):
            caption = lines[i].strip()
            i += 1
        story.append(KeepTogether([picture, paragraph(caption, 'caption')]))
    elif line.startswith('|'):
        table_lines = [line]
        while i < len(lines) and lines[i].strip().startswith('|'):
            table_lines.append(lines[i].strip())
            i += 1
        records = []
        for row in table_lines:
            cells = [c.strip() for c in row.strip('|').split('|')]
            if all(re.fullmatch(r'[:\- ]+', c) for c in cells):
                continue
            records.append([paragraph(c, 'table') for c in cells])
        table = Table(records, colWidths=[131, 342], repeatRows=1, hAlign='LEFT')
        table.setStyle(TableStyle([
            ('BACKGROUND', (0, 0), (-1, 0), colors.HexColor('#E8E8E2')),
            ('ROWBACKGROUNDS', (0, 1), (-1, -1), [colors.white, colors.HexColor('#F6F6F3')]),
            ('GRID', (0, 0), (-1, -1), .5, colors.HexColor('#D9D9D9')),
            ('VALIGN', (0, 0), (-1, -1), 'MIDDLE'),
            ('LEFTPADDING', (0, 0), (-1, -1), 9),
            ('RIGHTPADDING', (0, 0), (-1, -1), 9),
            ('TOPPADDING', (0, 0), (-1, -1), 6),
            ('BOTTOMPADDING', (0, 0), (-1, -1), 6),
        ]))
        story.extend([table, Spacer(1, 5)])
    else:
        story.append(paragraph(line))

def footer(canvas, doc):
    canvas.setTitle('静默层 项目说明')
    canvas.setAuthor('')
    canvas.setFont('YaHei', 8)
    canvas.setFillColor(colors.HexColor('#66685F'))
    canvas.drawString(56, 28, '静默层  The Quiet Level')
    canvas.drawRightString(A4[0] - 56, 28, str(doc.page))

doc = SimpleDocTemplate(str(DOCS / '项目说明.pdf'), pagesize=A4,
                        leftMargin=56, rightMargin=56, topMargin=38,
                        bottomMargin=43, title='静默层 项目说明')
doc.build(story, onFirstPage=footer, onLaterPages=footer)
print(f'Generated {DOCS / "项目说明.pdf"}')
