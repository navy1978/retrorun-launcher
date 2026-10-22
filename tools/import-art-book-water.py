#!/usr/bin/env python3
"""Prepare pinned Art Book Water SVGs as bounded PNG theme assets (host only)."""
import argparse
import concurrent.futures
import hashlib
import json
from pathlib import Path
import struct
import xml.etree.ElementTree as ET
import cairosvg
import subprocess

parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('repository',type=Path)
parser.add_argument('--revision',required=True)
args=parser.parse_args()
root=Path(__file__).resolve().parents[1]
revision=subprocess.check_output(['git','-C',str(args.repository),'rev-parse',args.revision+'^{commit}'],text=True).strip()
def source(path):
    return subprocess.check_output(['git','-C',str(args.repository),'show',revision+':'+path])
paths=subprocess.check_output(['git','-C',str(args.repository),'ls-tree','-r','--name-only',revision,'assets/logos'],text=True).splitlines()
paths=[p for p in paths if p.endswith('.svg')]
assert len(paths)>100, 'Incomplete theme source'
source_dir=root/'assets/art-book-water/logos'
output=root/'resources/themes/default/icons/systems'
source_dir.mkdir(parents=True,exist_ok=True);output.mkdir(parents=True,exist_ok=True)
version='CairoSVG '+cairosvg.__version__
def render(path):
    svg=source(path);name=Path(path).name
    (source_dir/name).write_bytes(svg)
    target=output/(Path(name).stem+'.png')
    override=root/'assets/retrorun-tools'/name
    if override.exists(): svg=override.read_bytes()
    document=ET.fromstring(svg)
    box=[float(v) for v in document.attrib['viewBox'].replace(',', ' ').split()] if 'viewBox' in document.attrib else [0,0,float(document.attrib['width']),float(document.attrib['height'])]
    scale=min(768/box[2],384/box[3])
    cairosvg.svg2png(bytestring=svg,write_to=str(target),output_width=max(1,round(box[2]*scale)),output_height=max(1,round(box[3]*scale)))
    png=target.read_bytes();width,height=struct.unpack('>II',png[16:24])
    assert width<=768 and height<=384
    return {'file':target.name,'source':path,'override':str(override.relative_to(root)) if override.exists() else None,'svg_sha256':hashlib.sha256(svg).hexdigest(),'png_sha256':hashlib.sha256(png).hexdigest(),'width':width,'height':height,'bytes':len(png)}
with concurrent.futures.ThreadPoolExecutor(max_workers=4) as pool:
    files=list(pool.map(render,paths))
expected={f['file'] for f in files}
# Locally prepared Tools wordmarks are maintained separately from upstream.
expected.update({'settings.png','about.png','logs.png','scripts.png','file-manager.png'})
# Only replace the old system asset collection; unrelated theme assets stay intact.
for path in output.glob('*.png'):
    if path.name not in expected:path.unlink()
manifest={'source':'https://github.com/navy1978/es-theme-art-book-water','commit':revision,'upstream':'Art Book Next / Anthony Caccese and contributors; console logos credited to Dan Patrick','license':'CC-BY-NC-SA-2.0','conversion':version,'arguments':'svg2png; preserve viewBox aspect ratio; maximum 768x384; transparent background','files':files}
(output/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
licenses=root/'resources/themes/default/licenses'
for original,name in [('LICENSE.md','art-book-water.md'),('CREDITS.md','art-book-water-credits.md'),('docs/upstream/Art-Book-Next-README.md','art-book-next-readme.md')]:
    (licenses/name).write_bytes(source(original))
(output/'SOURCE.md').write_text('''# System and Activity logos

From [Art Book Water](https://github.com/navy1978/es-theme-art-book-water),
revision `'''+revision+'''`. Original SVGs are retained in
`assets/art-book-water/logos/` in the launcher repository. PNGs are generated
by `tools/import-art-book-water.py` with transparent backgrounds, preserved
aspect ratios and a 768×384 maximum. No SVG engine runs on the handheld.

Artwork originates from Art Book Next by Anthony Caccese and contributors,
which credits Dan Patrick's console-logo collection. The assets remain under
CC BY-NC-SA 2.0, separate from launcher code. Preserve the notices in the theme's
licenses directory. `manifest.json` records source/output hashes and conversion.
`auto-lastplayed.png` and `imageviewer.png` label Activity collections.
The previous ES-DE system-graphics-mini asset collection has been replaced.

The additional `settings.png`, `about.png`, `logs.png`, `scripts.png` and `file-manager.png` are prepared by
`tools/prepare-tools-logos.py`; their outlined SVGs and separate provenance
manifest live in `assets/retrorun-tools/`. They use Changa One Italic by
Eduardo Tunni (SIL OFL 1.1). Settings reuses the gear in the upstream tools
logo; About, Logs, Scripts and File Manager use original geometric icons. The importer preserves
these additional files. Activity wordmarks also use the tracked local SVG overrides
for uniform lettering and icon metrics. See also the theme's Changa One license notice.
''')
print(json.dumps({'revision':revision,'images':len(files),'png_bytes':sum(f['bytes'] for f in files)}))
