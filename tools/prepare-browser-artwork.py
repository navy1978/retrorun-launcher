#!/usr/bin/env python3
"""Offline import of the two new transparent menu illustrations; no redraw."""
from pathlib import Path
import hashlib,json
from PIL import Image
ROOT=Path(__file__).resolve().parents[1]
SOURCE=ROOT/'assets/menu-blueprints/generated-20261025'
records=[]
for name in ('internet-archive','media'):
    original=SOURCE/(name+'.png')
    with Image.open(original) as opened:
        assert opened.format=='PNG' and opened.mode=='RGBA'
        image=opened.copy();assert image.getchannel('A').getextrema()[0]==0
    bounds=image.getchannel('A').getbbox();assert bounds
    image=image.crop(bounds);image.thumbnail((608,608),Image.Resampling.LANCZOS)
    canvas=Image.new('RGBA',(640,640));canvas.paste(image,((640-image.width)//2,(640-image.height)//2))
    target=ROOT/'resources/themes/default/tools'/name/'console.png';target.parent.mkdir(parents=True,exist_ok=True)
    canvas.save(target,optimize=True);target.chmod(0o644)
    records.append(dict(item=name,source_sha256=hashlib.sha256(original.read_bytes()).hexdigest(),visible_bounds=bounds,placed_size=image.size,canvas=[640,640],sha256=hashlib.sha256(target.read_bytes()).hexdigest()))
(SOURCE/'manifest.json').write_text(json.dumps({'provenance':'New imagegen illustrations, original supplied sheet used only as style reference; approved existing assets unchanged','preparation':'Preserve source alpha/RGB; trim only empty alpha margins; downsize aspect-fit on common 640px transparent canvas','artworks':records},indent=2)+'\n')
print('Prepared Internet Archive / Media: 640x640 RGBA, preserved aspect and alpha')
