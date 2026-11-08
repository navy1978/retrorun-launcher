"""All supported catalog systems ship artwork; generated derivatives match their manifest."""
from pathlib import Path
import hashlib,json,re,struct,sys
root=Path(sys.argv[1]);systems=root/'resources/themes/default/systems'
ids=re.findall(r'^\s*\{"([^"\n]+)",',(root/'src/catalog/SystemCatalog.h').read_text(),re.M)
assert ids
for name in ids:
    data=(systems/name/'console.png').read_bytes()
    assert data.startswith(b'\x89PNG\r\n\x1a\n'),name
harmony_path=root/'assets/artwork-harmony-20261108/manifest.json'
harmony=json.loads(harmony_path.read_text()) if harmony_path.exists() else {'artworks':[]}
replacements={entry['runtime']:entry for entry in harmony['artworks']}
assert len(replacements)==len(harmony['artworks']), 'Duplicate current artwork destinations'
manifest=json.loads((root/'assets/system-artwork-20261106/manifest.json').read_text())
for entry in manifest['artworks']:
    for kind in ('source','runtime'):
        data=(root/entry[kind]).read_bytes()
        expected=entry[kind+'_sha256']
        if entry[kind] in replacements:
            expected=replacements[entry[kind]]['runtime_sha256']
        assert hashlib.sha256(data).hexdigest()==expected,entry[kind]
    width,height,depth,color=struct.unpack('>IIBB',data[16:26])
    assert [width,height]==replacements.get(entry['runtime'],entry)['size'] and 0<max(width,height)<=640 and depth==8 and color==6,entry['system']
print(f'{len(ids)} catalog systems covered; new RGBA artwork sizes and manifest hashes verified')

for entry in harmony['artworks']:
    for kind in ('source','runtime'):
        path=root/entry[kind]
        assert root.resolve() in path.resolve().parents,entry[kind]
        data=path.read_bytes()
        assert data.startswith(b'\x89PNG\r\n\x1a\n'),entry[kind]
        assert hashlib.sha256(data).hexdigest()==entry[kind+'_sha256'],entry[kind]
    width,height,depth,color=struct.unpack('>IIBB',data[16:26])
    assert [width,height]==entry['size']==[640,640] and depth==8 and color==6,entry['runtime']
for card in ('storage-sd1','storage-sd2'):
    assert f'resources/themes/default/systems/{card}/console.png' in replacements,card
print(f"{len(replacements)} current harmonious derivatives verified, including SD cards and all menu illustrations")
