#!/usr/bin/env python3
"""Deterministic crop/unmatte of supplied replacement artwork; offline Pillow only.

No generation/redrawing or thresholding. All outputs share a 640x640 transparent
canvas; aspect fit only downsizes the large Backup artwork, never distorts it.
"""
from pathlib import Path
import hashlib
import json
from PIL import Image

ROOT=Path(__file__).resolve().parents[1]
SOURCE=ROOT/'assets/menu-blueprints/replacement-20261023'
CANVAS=640
REGIONS=[
 ('sheet.png','activity','auto-lastplayed',(0,0,385,422)),
 ('sheet.png','activity','imageviewer',(385,0,765,422)),
 ('sheet.png','activity','auto-retroachievements',(765,0,1133,422)),
 ('sheet.png','tools','diagnostics',(1133,0,1510,422)),
 ('sheet.png','tools','file-manager',(1510,0,1881,422)),
 ('sheet.png','tools','settings',(0,422,385,836)),
 ('sheet.png','tools','about',(385,422,765,836)),
 ('sheet.png','tools','logs',(765,422,1133,836)),
 ('sheet.png','tools','scripts',(1133,422,1510,836)),
 ('backup.png','tools','backup',(0,0,1536,1024)),
]

def unmatte(tile):
    output=Image.new('RGBA',tile.size);pixels=[]
    for rgb in tile.getdata():
        alpha=max(rgb)
        pixel=tuple(round(channel*255/alpha) for channel in rgb)+(alpha,) if alpha else (0,0,0,0)
        if any(abs(round(pixel[index]*alpha/255)-channel)>1 for index,channel in enumerate(rgb)):
            raise ValueError('Black-matte reconstruction exceeds one channel level')
        pixels.append(pixel)
    output.putdata(pixels)
    return output


def main():
    originals={}
    for name,size in [('sheet.png',(1881,836)),('backup.png',(1536,1024))]:
        image=Image.open(SOURCE/name)
        if image.format!='PNG' or image.mode!='RGB' or image.size!=size:
            raise ValueError('Unexpected supplied sheet format/dimensions: '+name)
        image.load();originals[name]=image
    entries=[]
    for name,section,key,region in REGIONS:
        tile=originals[name].crop(region);image=unmatte(tile)
        bounds=image.getchannel('A').getbbox()
        if not bounds:raise ValueError('Empty illustration: '+key)
        image=image.crop(bounds);trimmed=image.size
        # Preserve source pixels for small tiles. Only the large single Backup
        # illustration needs downsampling; final sizing remains the UI's job.
        image.thumbnail((CANVAS-32,CANVAS-32),Image.LANCZOS)
        canvas=Image.new('RGBA',(CANVAS,CANVAS));position=((CANVAS-image.width)//2,(CANVAS-image.height)//2)
        canvas.paste(image,position)
        path=ROOT/'resources/themes/default'/section/key/'console.png';path.parent.mkdir(parents=True,exist_ok=True)
        canvas.save(path,optimize=True);path.chmod(0o644)
        with Image.open(path) as check:
            check.load()
            if check.format!='PNG' or check.mode!='RGBA' or check.size!=(CANVAS,CANVAS) or check.getchannel('A').getextrema()[0]!=0 or check.tobytes()!=canvas.tobytes():
                raise ValueError('Output alpha/pixel verification failed: '+key)
        entries.append(dict(section=section,item=key,source=name,region=region,alpha_crop=bounds,
                            original_content_size=trimmed,placed_size=image.size,canvas_size=canvas.size,
                            sha256=hashlib.sha256(path.read_bytes()).hexdigest()))
    manifest=dict(sources_sha256={name:hashlib.sha256((SOURCE/name).read_bytes()).hexdigest() for name in originals},
                  method='deterministic crop; black unmatte alpha=max(R,G,B); normalized foreground; no threshold or redraw; common transparent canvas; downsize-only aspect fit',
                  maximum_black_reconstruction_error=1,artworks=entries)
    (SOURCE/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
    print('Verified 10 supplied replacement illustrations; 640x640 RGBA, preserved aspect, alpha and source reconstruction')

if __name__=='__main__':main()
