#!/usr/bin/env python3
"""Offline PNG derivatives for the approved 2026-11-08 illustration family.

Requires ImageMagick on the development machine only. No AI generation, recolor,
thresholding, compositing or caption redrawing; preserve approved RGBA pixels.
"""
from pathlib import Path
import hashlib
import json
import struct
import subprocess

ROOT = Path(__file__).resolve().parents[1]
DIRECTORY = ROOT/'assets/artwork-harmony-20261108'


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main():
    manifest = json.loads((DIRECTORY/'manifest.json').read_text())
    for entry in manifest['artworks']:
        source = ROOT/entry['source']
        if digest(source) != entry['source_sha256']:
            raise RuntimeError('Approved source changed: '+entry['source'])
        target = ROOT/entry['runtime']
        target.parent.mkdir(parents=True, exist_ok=True)
        # One proportional reduction. Real alpha, no black/white unmatting or
        # loss of faint detail; the renderer owns optical bounds and theme tint.
        subprocess.run(['magick', str(source), '-resize', '600x600>', '-strip',
                        '-background', 'none', '-gravity', 'center', '-extent',
                        '640x640', '-depth', '8', 'PNG32:'+str(target)], check=True)
        data = target.read_bytes()
        width,height,depth,kind = struct.unpack('>IIBB', data[16:26])
        if (width,height,depth,kind) != (640,640,8,6):
            raise RuntimeError('Expected bounded 8-bit RGBA PNG: '+entry['runtime'])
        entry['runtime_sha256'] = digest(target)
        entry['size'] = [width,height]
    (DIRECTORY/'manifest.json').write_text(json.dumps(manifest, indent=2)+'\n')
    print(f"Prepared {len(manifest['artworks'])} proportional RGBA runtime illustrations")


if __name__ == '__main__':
    main()
