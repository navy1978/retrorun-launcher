"""Exercise the actual autonomous CLI/protocol with disposable, offline content."""
from pathlib import Path
import re
import struct
import subprocess
import sys
import tempfile
import xml.etree.ElementTree as ET
from xml.sax.saxutils import escape

executable, source = map(Path, sys.argv[1:])
with tempfile.TemporaryDirectory(prefix='retrorun scraper cli ') as temporary:
    root = Path(temporary)
    games = root/'Game Boy with spaces'
    games.mkdir()
    for name in ('First game.gb', 'Second.gb'):
        (games/name).write_bytes(b'abc')
    config = root/'systems with spaces.cfg'
    config.write_text('<systemList><system><name>gb</name><fullname>Game Boy</fullname>'
                      '<path>'+escape(str(games))+'</path><extension>.gb</extension>'
                      '<command>/bin/false</command></system></systemList>')
    xml = games/'gamelist.xml'
    no_account = subprocess.run(
        [str(executable), '--systems', str(config), '--system', 'gb',
         '--screenscraper-account', str(root/'screenscraper-account.xml')],
        capture_output=True, text=True, timeout=10)
    assert no_account.returncode == 1
    assert 'ERROR Set a ScreenScraper account in Settings' in no_account.stdout
    initial = ('<gameList><game><path>./First game.gb</path><name>First</name><desc>Story</desc>'
               '<favorite>true</favorite><playcount>17</playcount><lastplayed>20261020</lastplayed></game>'
               '<game><path>./Second.gb</path><name>Second</name><favorite>true</favorite>'
               '<playcount>9</playcount></game></gameList>')
    xml.write_text(initial)
    cache = root/'cache'
    cache.mkdir()
    commit = re.search(r'LibretroDatabaseCommit = "([a-f0-9]+)"',
                      (source/'src/scrape/LibretroScraper.h').read_text()).group(1)
    def text(value):
        value = value.encode()
        return b'\xd9'+bytes([len(value)])+value
    records = b'\x82'+text('name')+text('Unrelated fixture')+text('sha1')+text('0'*40)+b'\xc0'
    (cache/('Nintendo - Game Boy-'+commit+'.rdb')).write_bytes(
        b'RARCHDB\0'+struct.pack('>Q',16+len(records))+records+b'\x81\xa5count\x01')
    def invoke(*arguments):
        return subprocess.run([str(executable),'--systems',str(config),'--system','gb',
                               '--cache',str(cache),*arguments],capture_output=True,text=True,timeout=10)
    # Cached unrelated hashes mean deterministic unmatched results, with no HTTP.
    for mode in ('missing','all'):
        result = invoke('--mode',mode)
        assert result.returncode == 0 and 'PROGRESS 2 2' in result.stdout and 'RESULT 0 2 0 0' in result.stdout, result
        saved_nodes=ET.parse(xml).getroot().findall('game')
        assert [n.findtext('name') for n in saved_nodes]==['First','Second']
        assert [n.findtext('playcount') for n in saved_nodes]==['17','9']
        assert all(n.find('image') is None and n.find('retrorunScrape').get('cover')=='generated' and n.find('retrorunScrape').get('state')=='partial' for n in saved_nodes)
    result = invoke('--operation','clear','--rom',str(games/'First game.gb'))
    assert result.returncode == 0 and 'RESULT 1 0 0 0' in result.stdout, result
    first, second = ET.parse(xml).getroot().findall('game')
    assert first.find('name') is None and first.findtext('favorite') == 'true'
    assert first.findtext('playcount') == '17' and first.findtext('lastplayed') == '20261020'
    assert second.findtext('name') == 'Second' and second.findtext('playcount') == '9'
    saved = xml.read_bytes()
    result = invoke('--operation','clear','--rom',str(root/'outside.gb'))
    assert result.returncode != 0 and result.stdout.startswith('ERROR ') and xml.read_bytes() == saved, result
    result = invoke('--operation','clear')
    assert result.returncode == 0 and 'RESULT 1 0 0 1' in result.stdout, result
    assert all(game.find('name') is None and game.findtext('favorite') == 'true'
               for game in ET.parse(xml).getroot().findall('game'))
    assert list((games/'.retrorun-metadata-backups').glob('*'))
    result = invoke('--mode','invalid')
    assert result.returncode != 0 and result.stdout.startswith('ERROR '), result
print('Autonomous offline CLI, progress/result/error protocol, target isolation and personal data passed')
