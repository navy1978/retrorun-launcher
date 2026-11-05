"""Archive-aware cores keep their multi-file packages intact; identify the archive itself."""
import pathlib,tempfile,zipfile,subprocess,sys,hashlib,struct,re,xml.etree.ElementTree as ET
backend,source=map(pathlib.Path,sys.argv[1:]);commit=re.search(r'LibretroDatabaseCommit = "([a-f0-9]+)"',(source/'src/scrape/LibretroScraper.h').read_text()).group(1)
def text(value):
    raw=value.encode();return b'\xd9'+bytes([len(raw)])+raw
with tempfile.TemporaryDirectory() as temporary:
    root=pathlib.Path(temporary);cache=root/'cache';cache.mkdir()
    for system,database in [('naomi','Sega - Naomi'),('atomiswave','Atomiswave'),('dos','DOS'),('arcade','FBNeo - Arcade Games'),('mame','MAME 2003-Plus'),('neogeo','FBNeo - Arcade Games')]:
        games=root/system;games.mkdir();(games/'images').mkdir();archive=games/'fixture.zip'
        with zipfile.ZipFile(archive,'w') as output:
            output.writestr('program.bin',b'own test code');output.writestr('data.bin',b'own test data')
        data=archive.read_bytes();sha=hashlib.sha1(data).hexdigest();record=b'\x83'+text('name')+text('Native package fixture')+text('sha1')+text(sha)+text('size')+b'\xce'+struct.pack('>I',len(data))+b'\xc0'
        (cache/(database+'-'+commit+'.rdb')).write_bytes(b'RARCHDB\0'+struct.pack('>Q',16+len(record))+record+b'\x81\xa5count\x01')
        (games/'images'/(sha+'-Named_Boxarts.png')).write_bytes(b'\x89PNG\r\n\x1a\n'+b'\0\0\0\x0dIHDR'+struct.pack('>II',1,1))
        config=root/'systems.xml';config.write_text('<systemList><system><name>'+system+'</name><path>'+str(games)+'</path><extension>.zip</extension><command>/bin/false</command></system></systemList>')
        result=subprocess.run([str(backend),'--systems',str(config),'--system',system,'--cache',str(cache),'--mode','all','--rom',str(archive)],capture_output=True,text=True,timeout=10)
        assert result.returncode==0 and 'RESULT 1 0 0 0' in result.stdout,(system,result.stdout,result.stderr)
        provenance=ET.parse(games/'gamelist.xml').getroot().find('game/retrorunScrape')
        assert provenance.get('sha1')==sha and provenance.get('archiveMember') is None
        assert archive.read_bytes()==data
print('Arcade/NeoGeo/Naomi/Atomiswave/DOS native multi-file ZIP identity and preservation passed')
