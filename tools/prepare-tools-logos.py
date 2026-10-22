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
names=('settings', 'about', 'logs', 'scripts', 'file-manager', 'auto-lastplayed', 'imageviewer', 'auto-retroachievements')
labels={'auto-lastplayed':'LAST PLAYED','imageviewer':'SCREENSHOTS','auto-retroachievements':'RETRO ACHIEVEMENTS'}
# One SVG canvas and one glyph scale: runtime menu logos use a uniform scale.
canvas_width,canvas_height=240,44
for name in names:
    svg = ET.Element(tag('svg'))
    ET.SubElement(svg, tag('title')).text = name.title()
    # Match the collection's 18.7-unit capital height and white italic lettering.
    scale = 18.7 / 640
    title=labels.get(name,name.replace('-', ' ').upper())
    measure=lambda text:sum(font['hmtx'][cmap[ord(c)]][0]*scale for c in text)
    lines=['']
    for word in title.split():
        candidate=(lines[-1]+' '+word).strip()
        if lines[-1] and measure(candidate)>canvas_width-39:lines.append(word)
        else:lines[-1]=candidate
    assert len(lines)<=2, 'Wordmark exceeds two-line layout'
    lettering=[]
    for line in lines:
        pen=SVGPathPen(glyphs);cursor=0
        for character in line:
            glyph=cmap[ord(character)]
            glyphs[glyph].draw(TransformPen(pen,(scale,0,0,-scale,cursor,0)))
            cursor+=font['hmtx'][glyph][0]*scale
        commands=pen.getCommands();bounds=BoundsPen(None);parse_path(commands,bounds)
        lettering.append((commands,bounds.bounds))
    icon_size,gap=22,5
    svg.set('viewBox',f'0 0 {canvas_width} {canvas_height}')
    start = 6
    icon = ET.SubElement(svg, tag('g'), {'transform': f'translate({start:.5f} {(canvas_height-icon_size)/2:.5f})', 'fill': '#FFFFFF'})
    if name == 'settings':
        ET.SubElement(icon, tag('path'), {'d': gear.attrib['d'], 'transform': 'translate(-43.708 -10.1)'})
    elif name == 'about':
        ET.SubElement(icon, tag('circle'), {'cx':'11', 'cy':'11', 'r':'9.5', 'fill':'none', 'stroke':'#FFFFFF', 'stroke-width':'2.5'})
        ET.SubElement(icon, tag('circle'), {'cx':'11', 'cy':'6', 'r':'1.6'})
        ET.SubElement(icon, tag('path'), {'d':'M9.5 9h3v8h-3z'})
    elif name == 'scripts':
        ET.SubElement(icon, tag('rect'), {'x':'1','y':'2','width':'20','height':'18','rx':'1','fill':'none','stroke':'#FFFFFF','stroke-width':'2'})
        ET.SubElement(icon, tag('path'), {'d':'M5 7l4 4-4 4M12 15h5','fill':'none','stroke':'#FFFFFF','stroke-width':'2'})
    elif name == 'file-manager':
        ET.SubElement(icon, tag('path'), {'d':'M1 5h8l2 3h10v12H1zM1 5V2h8l2 3h8v3','fill':'none','stroke':'#FFFFFF','stroke-width':'2','stroke-linejoin':'round'})
    elif name=='auto-lastplayed':
        ET.SubElement(icon, tag('circle'), {'cx':'11','cy':'11','r':'9','fill':'none','stroke':'#FFFFFF','stroke-width':'2'})
        ET.SubElement(icon, tag('path'), {'d':'M11 5v6l5 3M1 2v6h6','fill':'none','stroke':'#FFFFFF','stroke-width':'2'})
    elif name=='imageviewer':
        ET.SubElement(icon, tag('rect'), {'x':'1','y':'2','width':'20','height':'18','fill':'none','stroke':'#FFFFFF','stroke-width':'2'})
        ET.SubElement(icon, tag('path'), {'d':'M2 18l6-7 4 4 4-5 5 8','fill':'none','stroke':'#FFFFFF','stroke-width':'2'})
        ET.SubElement(icon, tag('circle'), {'cx':'7','cy':'7','r':'2'})
    elif name=='auto-retroachievements':
        ET.SubElement(icon, tag('path'), {'d':'M6 2h10v8c0 7-10 7-10 0zM6 5H2v3c0 4 5 5 6 5M16 5h4v3c0 4-5 5-6 5M11 15v5M6 21h10','fill':'none','stroke':'#FFFFFF','stroke-width':'2','stroke-linejoin':'round'})
    else:
        ET.SubElement(icon, tag('path'), {'d':'M4 1h10l5 5v15H4z', 'fill':'none', 'stroke':'#FFFFFF', 'stroke-width':'2', 'stroke-linejoin':'round'})
        ET.SubElement(icon, tag('path'), {'d':'M14 1v5h5M7 10h9M7 14h9M7 18h6', 'fill':'none', 'stroke':'#FFFFFF', 'stroke-width':'1.8'})
    for index,(commands,(left,top,right,bottom)) in enumerate(lettering):
        center=canvas_height/2+(index-(len(lettering)-1)/2)*22
        ET.SubElement(svg,tag('path'),{'d':commands,'fill':'#FFFFFF',
            'transform':f'translate({start+icon_size+gap-left:.5f} {center-(top+bottom)/2:.5f})'})
    data = ET.tostring(svg, encoding='utf-8', xml_declaration=True)
    (sources/(name+'.svg')).write_bytes(data)
    png = output/(name+'.png')
    cairosvg.svg2png(bytestring=data, write_to=str(png), output_width=768, output_height=round(canvas_height*768/canvas_width))
    records.append({'file':png.name, 'svg_sha256':hashlib.sha256(data).hexdigest(),
        'png_sha256':hashlib.sha256(png.read_bytes()).hexdigest()})
manifest = {'font':'Changa One Italic / Eduardo Tunni / SIL OFL 1.1',
    'font_sha256':hashlib.sha256(args.font.read_bytes()).hexdigest(),
    'font_source':'Art Book Next: _inc/fonts/ChangaOne-Italic.ttf',
    'gear_source':'Art Book Water assets/logos/tools.svg, first path; CC BY-NC-SA 2.0',
    'about_logs_scripts_file_manager_icons':'Original RetroRun geometric drawings',
    'layout':{'canvas_width':canvas_width,'canvas_height':canvas_height,'capital_height':18.7,'icon_box':22,'gap':5,'left':6},
    'conversion':'CairoSVG '+cairosvg.__version__, 'files':records}
(sources/'manifest.json').write_text(json.dumps(manifest, indent=2)+'\n')
print(json.dumps(manifest, indent=2))
