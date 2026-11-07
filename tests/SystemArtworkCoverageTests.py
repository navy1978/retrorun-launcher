"""All supported catalog systems ship artwork; generated derivatives match their manifest."""
from pathlib import Path
import hashlib,json,re,struct,sys
root=Path(sys.argv[1]);systems=root/'resources/themes/default/systems'
ids=re.findall(r'^\s*\{"([^"\n]+)",',(root/'src/catalog/SystemCatalog.h').read_text(),re.M)
assert ids
for name in ids:
    data=(systems/name/'console.png').read_bytes()
    assert data.startswith(b'\x89PNG\r\n\x1a\n'),name
manifest=json.loads((root/'assets/system-artwork-20261106/manifest.json').read_text())
for entry in manifest['artworks']:
    for kind in ('source','runtime'):
        data=(root/entry[kind]).read_bytes()
        assert hashlib.sha256(data).hexdigest()==entry[kind+'_sha256'],entry[kind]
    width,height,depth,color=struct.unpack('>IIBB',data[16:26])
    assert [width,height]==entry['size'] and 0<max(width,height)<=640 and depth==8 and color==6,entry['system']
print(f'{len(ids)} catalog systems covered; new RGBA artwork sizes and manifest hashes verified')
