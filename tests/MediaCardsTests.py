"""Two card catalogs, same names, local fixtures and immutable foreign storage."""
from pathlib import Path
import os,sys,tempfile,subprocess,xml.etree.ElementTree as ET,hashlib
service=sys.argv[1]
with tempfile.TemporaryDirectory(prefix='rr-media-cards-') as temporary:
    folder=Path(temporary);primary=folder/'sd1';secondary=folder/('b'*32);preferences=folder/'preferences/launcher.xml';preferences.parent.mkdir()
    for card in (primary,secondary):
        (card/'media').mkdir(parents=True)
        (card/'media/Twin.m3u').write_text('#EXTM3U\n#EXTINF:-1,Twin\nhttps://invalid.example.test/stream\n')
    def request(card,operation,extra=(),read_only=False):
        args=[service,'--operation',operation,'--preferences',str(preferences),'--root',str(card),'--cache-root',str(primary),'--per-card','true','--read-only','true' if read_only else 'false',*extra]
        process=subprocess.run(args,text=True,capture_output=True,timeout=15)
        result=ET.fromstring('\n'.join(line for line in process.stdout.splitlines() if not line.startswith('RETRORUN_PROGRESS ')))
        assert process.returncode==0 and 'error' not in result.attrib,(process.stdout,process.stderr)
        return result
    first=request(primary,'media-import',['--filename','Twin.m3u']).get('id')
    second=request(secondary,'media-import',['--filename','Twin.m3u']).get('id')
    assert first and second and first!=second
    assert request(primary,'media-list').find('playlist').get('id')==first
    assert request(secondary,'media-list').find('playlist').get('id')==second
    assert (primary/'media/.retrorun/playlists.xml').exists() and (secondary/'media/.retrorun/playlists.xml').exists()
    def fingerprint(card):return {str(path.relative_to(card)):hashlib.sha256(path.read_bytes()).hexdigest() for path in card.rglob('*') if path.is_file()}
    before=fingerprint(secondary)
    request(secondary,'media-rename',['--identifier',second,'--value','Private name'],True)
    assert request(secondary,'media-list',read_only=True).find('playlist').get('name')=='Private name'
    result=request(secondary,'media-open',['--identifier',second],True)
    assert os.path.commonpath([str(primary),result.get('catalog')])==str(primary)
    assert fingerprint(secondary)==before,'Read-only catalog operations modified the foreign card'
    # Legacy registrations remain visible on SD1; listing SD2 does not copy them.
    legacy=preferences.parent/'media/playlists.xml';legacy.parent.mkdir(exist_ok=True);legacy.write_text('<playlists><playlist id="'+'c'*32+'" name="Legacy" source="https://invalid.example.test/list"/></playlists>')
    third=folder/'sd3';third.mkdir()
    assert request(third,'media-list').find('playlist') is None
    # Listing a foreign card with no media folder does not provision it.
    fourth=folder/'empty';fourth.mkdir();request(fourth,'media-list',read_only=True);assert list(fourth.iterdir())==[]
print('Card-specific playlist catalogs and read-only overlays PASS')
