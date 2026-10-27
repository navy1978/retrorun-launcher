"""640x480 Activity delete confirmations with real worker boundaries."""
import os,sys,tempfile,subprocess,shutil,struct,zlib
from pathlib import Path
import xml.etree.ElementTree as ET
launcher,probe,system,library=map(Path,sys.argv[1:])
with tempfile.TemporaryDirectory(prefix='rr-activity-actions-') as temp:
    root=Path(temp);roms=root/'roms';roms.mkdir();shots=root/'shots';shots.mkdir()
    for name in ('one.nes','two.nes'):(roms/name).write_bytes(b'ROM')
    (roms/'one.srm').write_bytes(b'save')
    def chunk(kind,content):return struct.pack('>I',len(content))+kind+content+struct.pack('>I',zlib.crc32(kind+content)&0xffffffff)
    png=b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>IIBBBBB',2,2,8,6,0,0,0))+chunk(b'IDAT',zlib.compress((b'\0'+bytes((255,20,20,255))*2)*2))+chunk(b'IEND',b'')
    for name in ('one.png','two.png'):(shots/name).write_bytes(png);(shots/(name+'.identity')).write_text('fixture')
    for source,name in ((launcher,'retrorun-launcher'),(system,'retrorun-system-service'),(library,'retrorun-library-service')):shutil.copy2(source,root/name)
    (root/'resources').symlink_to(launcher.parent/'resources',target_is_directory=True)
    cfg=root/'retrorun.cfg';cfg.write_text('retrorun_screenshot_folder = '+str(shots)+'\n')
    systems=root/'systems.xml';systems.write_text(f'<systemList><system><name>nes</name><path>{roms}</path><extension>.nes</extension><command>/bin/true %ROM%</command><retrorun><config>{cfg}</config><workingDirectory>{root}</workingDirectory></retrorun></system></systemList>')
    (root/'launcher.xml').write_text('<launcher><sleepMinutes>0</sleepMinutes><uiSounds>false</uiSounds></launcher>')
    history=root/'activity.xml';history.write_text(f'<activity version="1"><game system="nes" path="{roms}/one.nes" launched="10" count="1"/><game system="nes" path="{roms}/two.nes" launched="9" count="1"/></activity>')
    commands=['Right','Right','Down','Return','PAD x','Return','Escape','Return','Left','Return','WAIT','PAD x','Down','Return','Left','Return','WAIT','Escape','Up','Return','PAD x','Down','Return','Escape','Down','Return','Left','Return','WAIT','PAD x','Down','Down','Return','Left','Return','WAIT']
    script=root/'steps';script.write_text('\n'.join(commands)+'\n')
    env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_RENDER_DRIVER='software',SDL_AUDIODRIVER='dummy',LD_PRELOAD=str(probe),RETRORUN_UI_SCRIPT=str(script),XDG_CACHE_HOME=str(root/'cache'))
    result=subprocess.run([str(root/'retrorun-launcher'),str(systems)],env=env,capture_output=True,text=True,timeout=35)
    assert result.returncode==0,(result.stdout,result.stderr)
    assert not list(shots.iterdir()),('Gallery delete single/all did not remove images and sidecars',list(shots.iterdir()),result.stdout,result.stderr)
    assert len(ET.parse(history).getroot())==0,'Last Played remove single/all failed'
    assert (roms/'one.nes').read_bytes()==b'ROM' and (roms/'two.nes').read_bytes()==b'ROM' and (roms/'one.srm').read_bytes()==b'save'
print('640x480 Activity screenshot/history options, cancel, confirmed single/all deletion and preserved ROMs/saves passed')
