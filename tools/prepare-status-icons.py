#!/usr/bin/env python3
"""Prepare default-theme PNGs from the bundled Tabler SVGs (development only).

Requires CairoSVG 2.8.2. Generated PNGs are shipped as assets; neither Python
nor an SVG renderer is needed to build or run the launcher.
"""
from pathlib import Path
import argparse
import xml.etree.ElementTree as ET

import cairosvg


def main():
    root = Path(__file__).resolve().parents[1]
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output', type=Path,
                        default=root/'resources/themes/default/icons/status')
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    for name in ('battery', 'wifi', 'clock', 'calendar', 'volume', 'volume-3', 'star'):
        svg = ET.parse(root/'resources/icons/tabler'/(name+'.svg'))
        for element in svg.iter():
            for key, value in tuple(element.attrib.items()):
                if value == 'currentColor':
                    element.set(key, '#dcdce1')
        cairosvg.svg2png(bytestring=ET.tostring(svg.getroot()), output_width=32,
                        output_height=32, write_to=str(args.output/(name+'.png')))


if __name__ == '__main__':
    main()
