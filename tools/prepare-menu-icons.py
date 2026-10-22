#!/usr/bin/env python3
"""Export existing SVG icon groups without outlined lettering (host CairoSVG).

No new artwork/font dependency at runtime. Source licenses remain in the theme.
"""
from pathlib import Path
import copy
import cairosvg
import xml.etree.ElementTree as ET

root=Path(__file__).resolve().parents[1]
ns='http://www.w3.org/2000/svg'
ET.register_namespace('',ns)
output=root/'resources/themes/default/icons/menu'
output.mkdir(parents=True,exist_ok=True)
for src in (root/'assets/retrorun-tools').glob('*.svg'):
    if src.stem.endswith('-icon'):
        continue
    group=next((n for n in ET.parse(src).getroot() if n.tag=='{'+ns+'}g'),None)
    if group is None:
        continue
    icon=copy.deepcopy(group)
    icon.attrib.pop('transform',None)
    svg=ET.Element('{'+ns+'}svg',{'viewBox':'-2 -2 26 26','width':'256','height':'256'})
    svg.append(icon)
    target=src.with_name(src.stem+'-icon.svg')
    target.write_bytes(ET.tostring(svg))
    cairosvg.svg2png(url=str(target),write_to=str(output/(src.stem+'.png')),output_width=256,output_height=256)
