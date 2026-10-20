#!/usr/bin/env python3
"""Split supplied correction and unmatte its opaque black background, no redraw.
Pillow is an offline preparation dependency only. No alpha/darkness threshold.
"""
from pathlib import Path
import hashlib
import json
from PIL import Image

root = Path(__file__).resolve().parent.parent
source = root/'assets/console-blueprints/megadrive-arcade-correction.png'
entries = []
with Image.open(source) as sheet:
    if sheet.format != 'PNG' or sheet.mode != 'RGBA' or sheet.size != (2079, 756):
        raise SystemExit('Unexpected correction PNG')
    sheet.load()
    for name, region in [('megadrive', (80, 45, 1070, 710)), ('arcade', (1260, 0, 1810, 710))]:
        tile = sheet.crop(region)
        output = Image.new('RGBA', tile.size)
        pixels = []
        # Invert compositing over black. A=max(R,G,B), normalized foreground
        # preserves hue; recompositing recovers the original RGB within 1 LSB.
        # Every nonblack source pixel survives, however faint its line.
        rgba = tile.load()
        for r, g, b, old_alpha in (rgba[x,y] for y in range(tile.height) for x in range(tile.width)):
            if old_alpha != 255:
                raise SystemExit('Expected the supplied opaque black-matted raster')
            a = max(r, g, b)
            pixel = tuple(round(c*255/a) for c in (r, g, b))+(a,) if a else (0, 0, 0, 0)
            if any(abs(round(pixel[i]*a/255)-c)>1 for i,c in enumerate((r,g,b))):
                raise SystemExit('Black-matte reconstruction failed')
            pixels.append(pixel)
        output.putdata(pixels)
        bounds = output.getchannel('A').getbbox()
        if not bounds:
            raise SystemExit('Empty drawing')
        output = output.crop(bounds)
        path = root/'resources/themes/default/systems'/name/'console.png'
        path.parent.mkdir(parents=True, exist_ok=True)
        output.save(path, format='PNG', optimize=True)
        path.chmod(0o644)
        with Image.open(path) as check:
            check.load()
            if check.format != 'PNG' or check.mode != 'RGBA' or check.tobytes()!=output.tobytes() or check.getchannel('A').getextrema()[0]!=0:
                raise SystemExit('Output PNG/alpha validation failed')
        entries.append({'artwork': name, 'region': region, 'alpha_crop': bounds, 'size': output.size,
                        'sha256': hashlib.sha256(path.read_bytes()).hexdigest()})
(root/'assets/console-blueprints/correction-manifest.json').write_text(json.dumps({
    'source_sha256': hashlib.sha256(source.read_bytes()).hexdigest(),
    'method': 'opaque-black unmatte: alpha=max(R,G,B); foreground=RGB*255/alpha; no threshold/redraw',
    'max_black_reconstruction_error': 1, 'artworks': entries}, indent=2)+'\n')
print('Verified corrected Mega Drive and Arcade PNGs, alpha and black reconstruction')
