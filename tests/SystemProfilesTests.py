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
    assert (root/'systems.xml.before-profiles-v4').read_text()==original
    changed=current.read_bytes();again=upgrade();assert again.get('added')=='0' and again.get('extended')=='0' and current.read_bytes()==changed
    # Upgrade a known factory core without resetting explicitly customized cores
    # or deleting user-supplied alternatives and runtime directories.
    baseline.write_text('<systemList><system><name>dreamcast</name><retrorun><core>flycast2022_libretro.so</core></retrorun></system><system><name>naomi</name><retrorun><core>flycast2022_libretro.so</core></retrorun></system></systemList>')
    def profile(name):
        return '<system><name>'+name+'</name><retrorun><core label="Flycast 2021 LE">flycast2021le_libretro.so</core><cores><core label="Flycast 2022">flycast2022_libretro.so</core><core label="Flycast">flycast_libretro.so</core></cores><legacySaveCore>flycast2022_libretro.so</legacySaveCore></retrorun></system>'
    factory.write_text('<systemList>'+profile('dreamcast')+profile('naomi')+'</systemList>')
    current.write_text('<systemList><!-- keep --><system><name>dreamcast</name><retrorun><core>flycast2022_libretro.so</core><saveDirectory>/custom/saves</saveDirectory><cores><core label="Personal">personal_libretro.so</core></cores></retrorun></system><system><name>naomi</name><retrorun><core>custom_libretro.so</core><cores><core label="User label">flycast_libretro.so</core></cores></retrorun></system></systemList>')
    upgrade();systems={item.findtext('name'):item for item in ET.parse(current).getroot()}
    dc=systems['dreamcast'].find('retrorun');naomi=systems['naomi'].find('retrorun')
    assert dc.findtext('core')=='flycast2021le_libretro.so'
    assert dc.findtext('saveDirectory')=='/custom/saves'
    assert dc.findtext('legacySaveCore')=='flycast2022_libretro.so'
    assert [c.text for c in dc.findall('cores/core')]==['personal_libretro.so','flycast2022_libretro.so','flycast_libretro.so']
    assert naomi.findtext('core')=='custom_libretro.so'
    assert naomi.find('cores/core').get('label')=='User label'
    assert 'flycast2021le_libretro.so' in [c.text for c in naomi.findall('cores/core')]
    assert '<!-- keep -->' in current.read_text()
    changed=current.read_bytes();again=upgrade();assert again.get('added')=='0' and again.get('extended')=='0' and current.read_bytes()==changed
    # Multiple historically shipped names may resolve to one canonical core.
    baseline.write_text('<systemList><system><name>dreamcast</name><retrorun><core>old.so</core><cores><core>alias.so</core></cores></retrorun></system></systemList>')
    factory.write_text('<systemList><system><name>dreamcast</name><retrorun><core label="Canonical">new.so</core></retrorun></system></systemList>')
    current.write_text('<systemList><system><name>dreamcast</name><retrorun><core>alias.so</core></retrorun></system></systemList>')
    upgrade();assert ET.parse(current).getroot().findtext('system/retrorun/core')=='new.so'
    # Dedicated arcade collections are added exactly once, with scoped defaults.
    baseline.write_text('<systemList><system><name>arcade</name><extension>.zip .7z</extension><retrorun><core>fbneo_libretro.so</core></retrorun></system></systemList>')
    factory.write_text('<systemList><system><name>arcade</name><extension>.zip</extension><retrorun><core>mame2003_plus_libretro.so</core><cores><core>fbneo_libretro.so</core></cores></retrorun></system><system><name>fbneo-tate</name><path>/storage/roms/fbneo-tate</path><retrorun><core>fbneo_libretro.so</core><defaults><setting key="retrorun_tate_mode" value="enabled"/></defaults></retrorun></system></systemList>')
    current.write_text('<systemList><system><name>arcade</name><extension>.zip .7z</extension><path>/custom/arcade</path><retrorun><core>fbneo_libretro.so</core></retrorun></system></systemList>')
    assert upgrade().get('added')=='1'
    systems={item.findtext('name'):item for item in ET.parse(current).getroot()}
    assert systems['arcade'].findtext('retrorun/core')=='mame2003_plus_libretro.so'
    assert systems['arcade'].findtext('path')=='/custom/arcade'
    assert systems['fbneo-tate'].find('retrorun/defaults/setting').get('value')=='enabled'
    changed=current.read_bytes();assert upgrade().get('added')=='0' and current.read_bytes()==changed
print('Factory profile upgrade preserves custom settings, comments, backup and idempotence')
