#!/usr/bin/env python3
"""Build-time only: verify supplied masters and prepare bounded RGBA stickers.
Requires ImageMagick on the asset preparation host, never on the handheld.
"""
from pathlib import Path
import argparse, hashlib, json, shutil, struct, subprocess
root = Path(__file__).resolve().parents[1]
p = argparse.ArgumentParser(description=__doc__)
p.add_argument('source', type=Path)
a = p.parse_args()
master = root/'assets/no-cover-stickers'
runtime = root/'resources/themes/default/no-cover'
manifest = json.loads((a.source/'manifest.json').read_text())
assert len(manifest['assets']) == 12
# Verify BOTH supplied manifests before copying anything.
sums = {line.split()[1].lstrip('*'): line.split()[0] for line in (a.source/'SHA256SUMS').read_text().splitlines() if line.strip()}
for i, entry in enumerate(manifest['assets'], 1):
    assert entry['file'] == f'no-cover-{i:02}.png'
    data = (a.source/entry['file']).read_bytes()
    assert hashlib.sha256(data).hexdigest() == entry['sha256'] == sums[entry['file']]
    assert data[:8] == b'\x89PNG\r\n\x1a\n' and data[25] == 6
    assert struct.unpack('>II', data[16:24]) == (entry['width'], entry['height'])
master.mkdir(parents=True, exist_ok=True)
runtime.mkdir(parents=True, exist_ok=True)
for entry in manifest['assets']:
    source = a.source/entry['file']
    if source.resolve() != (master/source.name).resolve(): shutil.copy2(source, master/source.name)
    subprocess.run(['magick', str(source), '-resize', '512x384>', '-strip', 'PNG32:'+str(runtime/source.name)], check=True)
for name in ('manifest.json', 'SHA256SUMS'):
    if (a.source/name).resolve() != (master/name).resolve(): shutil.copy2(a.source/name, master/name)
for src, dst in [('main.ttf','font.ttf'), ('OFL.txt','OFL.txt')]:
    shutil.copy2(root/'resources/themes/art-book-water-native/fonts'/src, runtime/dst)
license_file = runtime/'OFL.txt'
license_file.write_text('\n'.join(line.rstrip() for line in license_file.read_text().splitlines())+'\n')
hashes = {f.name: hashlib.sha256(f.read_bytes()).hexdigest() for f in sorted(runtime.iterdir()) if f.suffix in ('.png','.ttf')}
(runtime/'SHA256SUMS').write_text(''.join(value+'  '+name+'\n' for name,value in hashes.items()))
(runtime/'manifest.json').write_text(json.dumps({'version':1,'files':hashes},indent=2)+'\n')
print('Verified 12 masters; prepared bounded RGBA runtime assets and licensed font')
