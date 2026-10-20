#!/usr/bin/env python3
"""Lossless asset preparation only: split the maintainer's 24-drawing sheet.
Requires Pillow on the asset-preparation host, never on the launcher/device.
No drawing, resizing, palette conversion, thresholding or runtime code generation.
"""
import argparse
import hashlib
import json
import subprocess
import sys
from pathlib import Path
from PIL import Image

# Explicit gutters from visual inspection; uniform grid cuts would clip the
# N64 controller, Dreamcast controller and some captions. Keys are artwork
# names, not an instruction to enable these systems in the OS catalog.
ROWS = [
    (0, 278, [0, 296, 538, 774, 1090, 1264, 1536],
     ['megadrive', 'snes', 'nes', 'n64', 'gb', 'gba']),
    (278, 501, [0, 274, 498, 780, 1016, 1254, 1536],
     ['gbc', 'nds', 'mastersystem', 'gamegear', 'saturn', 'dreamcast']),
    (501, 739, [0, 292, 518, 772, 1022, 1287, 1536],
     ['psx', 'ps2', 'psp', 'psvita', 'xbox', 'xbox360']),
    (739, 1024, [0, 291, 542, 774, 1033, 1284, 1536],
     ['atari2600', 'atarilynx', 'pcengine', 'neogeo', 'tg16', 'wonderswan']),
]

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--sheet', type=Path, default=Path('assets/console-blueprints/sheet.png'))
    parser.add_argument('--output', type=Path, default=Path('resources/themes/default/systems'))
    parser.add_argument('--manifest', type=Path, default=Path('assets/console-blueprints/manifest.json'))
    args = parser.parse_args()
    with Image.open(args.sheet) as source:
        if source.format != 'PNG' or source.mode != 'RGBA' or source.size != (1536, 1024):
            raise SystemExit('Expected the supplied 1536x1024 RGBA PNG sheet')
        source.load()
        entries = []
        for top, bottom, columns, names in ROWS:
            for index, name in enumerate(names):
                region = (columns[index], top, columns[index+1], bottom)
                tile = source.crop(region)
                # Trim only wholly transparent outer rows/columns. Preserve
                # every remaining RGBA pixel, including faint antialiased ink.
                bounds = tile.getchannel('A').getbbox()
                if not bounds:
                    raise SystemExit(f'Empty drawing: {name}')
                image = tile.crop(bounds)
                if image.getchannel('A').getextrema()[0] != 0:
                    raise SystemExit(f'No genuine transparent background: {name}')
                path = args.output/name/'console.png'
                path.parent.mkdir(parents=True, exist_ok=True)
                image.save(path, format='PNG', optimize=True)
                path.chmod(0o644)
                with Image.open(path) as check:
                    check.load()
                    if check.format != 'PNG' or check.mode != 'RGBA' or check.tobytes() != image.tobytes():
                        raise SystemExit(f'PNG verification failed: {name}')
                entries.append({'artwork': name, 'region': region, 'alpha_crop': bounds,
                                'size': image.size, 'sha256': hashlib.sha256(path.read_bytes()).hexdigest()})
        manifest = {'source_sha256': hashlib.sha256(args.sheet.read_bytes()).hexdigest(),
                    'method': 'lossless RGBA crop; alpha-zero margin trim only', 'artworks': entries}
        args.manifest.parent.mkdir(parents=True, exist_ok=True)
        args.manifest.write_text(json.dumps(manifest, indent=2)+'\n')
        print(f'Imported and verified {len(entries)} transparent PNG drawings')
    # Reapply the later maintainer correction after the original sheet, so a
    # complete reimport cannot silently restore the wrong Mega Drive picture.
    if args.sheet.resolve()==(Path(__file__).resolve().parent.parent/'assets/console-blueprints/sheet.png') and args.output==Path('resources/themes/default/systems'):
        subprocess.run([sys.executable, str(Path(__file__).with_name('import-console-blueprint-correction.py'))], check=True)

if __name__ == '__main__':
    main()
