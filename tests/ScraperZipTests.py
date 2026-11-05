"""Actual backend, synthetic ZIPs + cached metadata/artwork; zero network."""
import hashlib
from pathlib import Path
import re
import resource
import struct
import subprocess
import sys
import tempfile
import xml.etree.ElementTree as ET
import zipfile
import zlib
from xml.sax.saxutils import escape

backend, source = map(Path, sys.argv[1:])
commit = re.search(r'LibretroDatabaseCommit = "([a-f0-9]+)"',
                  (source/'src/scrape/LibretroScraper.h').read_text()).group(1)

def text(value):
    value = value.encode()
    return b'\xd9'+bytes([len(value)])+value

with tempfile.TemporaryDirectory(prefix='rr-zip-scraper-') as tmp:
    root = Path(tmp)
    games, cache = root/'snes', root/'cache'
    games.mkdir(); cache.mkdir(); (games/'images').mkdir()
    config = root/'systems.cfg'
    config.write_text('<systemList><system><name>snes</name><path>'+escape(str(games))+
        '</path><extension>.sfc .smc .zip</extension><command>/bin/false</command></system></systemList>')
    # 36 MiB inflated content verifies bounded streaming, not a ROM-sized buffer.
    payload = b'synthetic-rom-data' * 1024
    large = root/'large.sfc'
    digest = hashlib.sha1()
    with large.open('wb') as out:
        for _ in range(2048):
            out.write(payload); digest.update(payload)
    sha = digest.hexdigest()
    record = (b'\x84'+text('name')+text('Known ZIP fixture')+text('sha1')+text(sha)+
              text('size')+b'\xce'+struct.pack('>I', large.stat().st_size)+
              text('developer')+text('Fixture studio')+b'\xc0')
    (cache/('Nintendo - Super Nintendo Entertainment System-'+commit+'.rdb')).write_bytes(
        b'RARCHDB\0'+struct.pack('>Q',16+len(record))+record+b'\x81\xa5count\x01')
    # Fully decodable PNG: CPU fallback now distinguishes corrupt headers.
    def chunk(kind, payload):
        return struct.pack('>I',len(payload))+kind+payload+struct.pack('>I',zlib.crc32(kind+payload))
    png=(b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>IIBBBBB',1,1,8,6,0,0,0))+
         chunk(b'IDAT',zlib.compress(b'\0\x10\x20\x30\xff'))+chunk(b'IEND',b''))
    (games/'images'/(sha+'-Named_Boxarts.png')).write_bytes(png)
    zipped = games/'Unrelated filename.ZIP'
    with zipfile.ZipFile(zipped, 'w', compression=zipfile.ZIP_DEFLATED) as out:
        out.write(large, 'nested/game.SFC')
        out.writestr('__MACOSX/._game.SFC', b'ignored metadata')
        out.writestr('readme.txt', b'not a ROM')
    before = zipped.read_bytes()

    def invoke(path, mode='all'):
        return subprocess.run([str(backend), '--systems', str(config), '--system', 'snes',
            '--cache', str(cache), '--mode', mode, '--rom', str(path)],
            capture_output=True, text=True, timeout=20)

    result = invoke(zipped)
    assert result.returncode == 0 and 'RESULT 1 0 0 0' in result.stdout, result
    xml = games/'gamelist.xml'
    node = ET.parse(xml).getroot().find('game')
    assert node.findtext('path') == './'+zipped.name
    assert node.findtext('name') == 'Known ZIP fixture'
    provenance = node.find('retrorunScrape').attrib
    assert provenance['sha1'] == sha and provenance['archiveMember'] == 'nested/game.SFC'
    assert int(provenance['contentSize']) == large.stat().st_size
    assert zipped.read_bytes() == before
    xml_before = ET.tostring(ET.fromstring(ET.tostring(ET.parse(xml).getroot().find("game"))))
    assert 'RESULT 0 0 0 1' in invoke(zipped, 'missing').stdout

    for filename, members in [('multiple.zip', [('a.sfc', b'a'), ('b.sfc', b'b')]),
                              ('foreign.zip', [('game.nes', b'a')]),
                              ('unsafe.zip', [('../game.sfc', b'a')]),
                              ('empty.zip', [('game.sfc', b'')])]:
        path = games/filename
        with zipfile.ZipFile(path, 'w') as out:
            for name, content in members: out.writestr(name, content)
        result = invoke(path)
        assert 'RESULT 0 0 1 0' in result.stdout and ET.tostring(ET.fromstring(ET.tostring(ET.parse(xml).getroot().find("game")))) == xml_before, result
    corrupt = games/'corrupt.zip'
    with zipfile.ZipFile(corrupt, 'w') as out: out.writestr('game.sfc', b'abcdef')
    data = bytearray(corrupt.read_bytes()); data[data.index(b'abcdef')] ^= 1
    corrupt.write_bytes(data)
    assert 'RESULT 0 0 1 0' in invoke(corrupt).stdout and ET.tostring(ET.fromstring(ET.tostring(ET.parse(xml).getroot().find("game")))) == xml_before
    assert not list(games.glob('*.tmp.*')) and not list(games.glob('retrorun-zip-*'))
    # Linux reports KiB. Leave headroom for shared libraries; a whole 36 MiB ROM
    # buffer would exceed this bound on the test VM (normal backend is < 20 MiB).
    rss = resource.getrusage(resource.RUSAGE_CHILDREN).ru_maxrss
    if sys.platform.startswith('linux'):
        assert rss < 48*1024, ('ZIP backend uses excessive RAM', rss)
    print('ZIP exact hash/size, cached metadata, CRC/errors and bounded streaming passed; peak child RSS:', rss)
