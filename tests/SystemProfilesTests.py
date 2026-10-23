import sys,tempfile,pathlib,subprocess,xml.etree.ElementTree as ET
service=sys.argv[1]
with tempfile.TemporaryDirectory() as temporary:
    root=pathlib.Path(temporary);factory=root/'factory.xml';current=root/'systems.xml';baseline=root/'baseline.xml'
    baseline.write_text('<systemList><system><name>gb</name><extension>.gb</extension></system><system><name>nes</name><extension>.nes</extension></system></systemList>')
    factory.write_text('<systemList><system><name>gb</name><extension>.gb .zip</extension></system><system><name>nes</name><extension>.nes .zip</extension></system><system><name>saturn</name><extension>.cue .chd</extension></system></systemList>')
    original='<systemList><!-- user comment --><system><name>gb</name><extension>.gb</extension><path>custom</path></system><system><name>nes</name><extension>.NES .fds</extension></system><system><name>custom</name><extension>.custom</extension></system></systemList>'
    current.write_text(original)
    def upgrade():
        reply=subprocess.run([service,'--operation','upgrade-systems','--systems',str(factory),'--config',str(current),'--baseline',str(baseline)],capture_output=True,timeout=5)
        assert reply.returncode==0,reply.stdout
        return ET.fromstring(reply.stdout)
    assert upgrade().get('added')=='1'
    systems={item.findtext('name'):item for item in ET.parse(current).getroot()}
    assert systems['gb'].findtext('extension')=='.gb .zip' and systems['gb'].findtext('path')=='custom'
    assert systems['nes'].findtext('extension')=='.NES .fds' and 'custom' in systems and 'saturn' in systems
    assert (root/'systems.xml.before-profiles-v2').read_text()==original
    changed=current.read_bytes();again=upgrade();assert again.get('added')=='0' and again.get('extended')=='0' and current.read_bytes()==changed
print('Factory profile upgrade preserves custom settings, comments, backup and idempotence')
