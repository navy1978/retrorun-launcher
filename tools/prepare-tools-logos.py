#!/usr/bin/env python3
"""Generate theme wordmarks offline. Requires host-only fontTools and CairoSVG.

Pass the original Art Book Next ChangaOne-Italic.ttf using --font. All shipped
lettering is outlined SVG / PNG; no font or SVG dependency is added at runtime.
"""
import argparse
import hashlib
import json
from pathlib import Path
import xml.etree.ElementTree as ET

import cairosvg
from fontTools.ttLib import TTFont
from fontTools.pens.svgPathPen import SVGPathPen
from fontTools.pens.transformPen import TransformPen
from fontTools.pens.boundsPen import BoundsPen
from fontTools.svgLib.path import parse_path

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--font', type=Path, required=True)
args = parser.parse_args()
root = Path(__file__).resolve().parents[1]
sources = root / 'assets/retrorun-tools'
output = root / 'resources/themes/default/icons/systems'
sources.mkdir(parents=True, exist_ok=True)
font = TTFont(args.font)
assert font['name'].getDebugName(1) == 'Changa One'
assert font['name'].getDebugName(2) == 'Italic'
glyphs = font.getGlyphSet()
cmap = font.getBestCmap()
ns = 'http://www.w3.org/2000/svg'
ET.register_namespace('', ns)
tag = lambda name: '{' + ns + '}' + name
# Reuse the existing collection's solid gear, keeping its original attribution.
gear = ET.parse(root / 'assets/art-book-water/logos/tools.svg').getroot()[0]
records = []
for name in ('settings', 'about', 'logs'):
    svg = ET.Element(tag('svg'), {'viewBox': '0 0 200 40'})
    ET.SubElement(svg, tag('title')).text = name.title()
    # Match the collection's 18.7-unit capital height and white italic lettering.
    scale = 18.7 / 640
    pen = SVGPathPen(glyphs)
    cursor = 0
    for character in name.upper():
        glyph = cmap[ord(character)]
        glyphs[glyph].draw(TransformPen(pen, (scale, 0, 0, -scale, cursor, 0)))
        cursor += font['hmtx'][glyph][0] * scale
    lettering = pen.getCommands()
    bounds = BoundsPen(None)
    parse_path(lettering, bounds)
    left, top, right, bottom = bounds.bounds
    text_width = right-left
    icon_size, gap = 22, 5
    start = (200-icon_size-gap-text_width)/2
    icon = ET.SubElement(svg, tag('g'), {'transform': f'translate({start:.5f} 9)', 'fill': '#FFFFFF'})
    if name == 'settings':
        ET.SubElement(icon, tag('path'), {'d': gear.attrib['d'], 'transform': 'translate(-43.708 -10.1)'})
    elif name == 'about':
        ET.SubElement(icon, tag('circle'), {'cx':'11', 'cy':'11', 'r':'9.5', 'fill':'none', 'stroke':'#FFFFFF', 'stroke-width':'2.5'})
        ET.SubElement(icon, tag('circle'), {'cx':'11', 'cy':'6', 'r':'1.6'})
        ET.SubElement(icon, tag('path'), {'d':'M9.5 9h3v8h-3z'})
    else:
        ET.SubElement(icon, tag('path'), {'d':'M4 1h10l5 5v15H4z', 'fill':'none', 'stroke':'#FFFFFF', 'stroke-width':'2', 'stroke-linejoin':'round'})
        ET.SubElement(icon, tag('path'), {'d':'M14 1v5h5M7 10h9M7 14h9M7 18h6', 'fill':'none', 'stroke':'#FFFFFF', 'stroke-width':'1.8'})
    ET.SubElement(svg, tag('path'), {'d':lettering, 'fill':'#FFFFFF',
        'transform':f'translate({start+icon_size+gap-left:.5f} {20-(top+bottom)/2:.5f})'})
    data = ET.tostring(svg, encoding='utf-8', xml_declaration=True)
    (sources/(name+'.svg')).write_bytes(data)
    png = output/(name+'.png')
    cairosvg.svg2png(bytestring=data, write_to=str(png), output_width=768, output_height=154)
    records.append({'file':png.name, 'svg_sha256':hashlib.sha256(data).hexdigest(),
        'png_sha256':hashlib.sha256(png.read_bytes()).hexdigest()})
manifest = {'font':'Changa One Italic / Eduardo Tunni / SIL OFL 1.1',
    'font_sha256':hashlib.sha256(args.font.read_bytes()).hexdigest(),
    'font_source':'Art Book Next: _inc/fonts/ChangaOne-Italic.ttf',
    'gear_source':'Art Book Water assets/logos/tools.svg, first path; CC BY-NC-SA 2.0',
    'about_logs_icons':'Original RetroRun geometric drawings',
    'conversion':'CairoSVG '+cairosvg.__version__, 'files':records}
(sources/'manifest.json').write_text(json.dumps(manifest, indent=2)+'\n')
print(json.dumps(manifest, indent=2))
