#!/usr/bin/env python3
"""Losslessly split the maintainer's Activity/Tools illustration sheet (Pillow, offline only)."""
from pathlib import Path
import hashlib
import json
from PIL import Image
root = Path(__file__).resolve().parent.parent
source = root/'assets/menu-blueprints/sheet.png'
columns = [0, 450, 884, 1342, 1774]
rows = [0, 445, 887]
entries = []
keys = [[('activity','auto-lastplayed'),('activity','imageviewer'),('activity','auto-retroachievements'),('tools','settings')],
        [('tools','about'),('tools','logs'),('tools','scripts'),('tools','file-manager')]]
with Image.open(source) as sheet:
    if sheet.format!='PNG' or sheet.mode!='RGBA' or sheet.size!=(1774,887):
        raise SystemExit('Unexpected menu artwork sheet')
    sheet.load()
    for y,row in enumerate(keys):
        for x,(section,key) in enumerate(row):
            region = (columns[x],rows[y],columns[x+1],rows[y+1])
            tile = sheet.crop(region)
            bounds = tile.getchannel('A').getbbox()
            if not bounds:raise SystemExit('Empty drawing')
            image = tile.crop(bounds)
            path = root/'resources/themes/default'/section/key/'console.png'
            path.parent.mkdir(parents=True,exist_ok=True)
            image.save(path,format='PNG',optimize=True);path.chmod(0o644)
            with Image.open(path) as check:
                check.load()
                if check.mode!='RGBA' or check.format!='PNG' or check.tobytes()!=image.tobytes() or check.getchannel('A').getextrema()[0]!=0:
                    raise SystemExit('PNG pixel/alpha verification failed')
            entries.append({'section':section,'item':key,'region':region,'alpha_crop':bounds,'size':image.size,'sha256':hashlib.sha256(path.read_bytes()).hexdigest()})
(root/'assets/menu-blueprints/manifest.json').write_text(json.dumps({'source_sha256':hashlib.sha256(source.read_bytes()).hexdigest(),'method':'lossless RGBA crop; trim alpha-zero margins only','artworks':entries},indent=2)+'\n')
print('Verified eight transparent menu illustrations without redraw/resampling')

# Later maintainer replacement is authoritative after the original eight crops.
if (root/'assets/menu-blueprints/replacement-20261023/sheet.png').exists():
    import subprocess,sys
    subprocess.run([sys.executable,str(root/'tools/import-menu-blueprints-replacement.py')],check=True)
