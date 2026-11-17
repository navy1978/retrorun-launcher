"""Real UI: preference persistence and shared typography at handheld/HD sizes."""
import os,sys,tempfile,subprocess,shutil,struct,zlib
from pathlib import Path
import xml.etree.ElementTree as ET
launcher,probe=map(lambda p:Path(p).resolve(),sys.argv[1:])
out=Path(os.environ.get('RETRORUN_PREVIEW_DIR',tempfile.mkdtemp(prefix='rr-responsive-previews-')));out.mkdir(parents=True,exist_ok=True)
def png(path):
    def chunk(kind,data):return struct.pack('>I',len(data))+kind+data+struct.pack('>I',zlib.crc32(kind+data)&0xffffffff)
    raw=b''.join(b'\0'+bytes([40,100,180])*128 for _ in range(128))
    path.write_bytes(b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>IIBBBBB',128,128,8,2,0,0,0))+chunk(b'IDAT',zlib.compress(raw))+chunk(b'IEND',b''))
with tempfile.TemporaryDirectory(prefix='rr-responsive-ui-') as temporary:
    root=Path(temporary);binary=root/'retrorun-launcher';shutil.copy2(launcher,binary)
    (root/'resources').symlink_to(launcher.parent/'resources');(root/'retrorun-library-service').symlink_to(launcher.parent/'retrorun-library-service')
    roms=root/'roms';roms.mkdir();png(roms/'cover.png')
    for name in ('alpha','beta'):(roms/(name+'.nes')).write_bytes(b'owned UI fixture')
    (roms/'gamelist.xml').write_text('<gameList>'+''.join(f'<game><path>./{name}.nes</path><name>{name.title()} — A long fixture title</name><image>./cover.png</image></game>' for name in ('alpha','beta'))+'</gameList>')
    systems=root/'systems.xml';systems.write_text(f'<systemList><system><name>nes</name><fullname>Nintendo Entertainment System</fullname><path>{roms}</path><extension>.nes</extension><command>/bin/true %ROM%</command></system></systemList>')
    (root/'activity.xml').write_text(f'<activity version="1"><game system="nes" path="{roms}/alpha.nes" launched="1794900000" count="4"/><game system="nes" path="{roms}/beta.nes" launched="1794890000" count="1"/></activity>')
    settings=root/'launcher.xml';script=root/'steps'
    env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_RENDER_DRIVER='software',SDL_AUDIODRIVER='dummy',LD_PRELOAD=str(probe),RETRORUN_UI_SCRIPT=str(script),XDG_CACHE_HOME=str(root/'cache'))
    def run(steps,width=480,height=320):
        script.write_text('\n'.join(steps)+'\n')
        result=subprocess.run([str(binary),str(systems)],env=dict(env,RETRORUN_UI_WIDTH=str(width),RETRORUN_UI_HEIGHT=str(height)),capture_output=True,text=True,timeout=25)
        assert result.returncode==0,(result.stdout,result.stderr)
    settings.write_text('<launcher><sleepMinutes>0</sleepMinutes><nativeTheme>gameboy</nativeTheme><highContrast>false</highContrast><animationLevel>off</animationLevel><uiSounds>false</uiSounds></launcher>')
    # Missing fontSize means Normal. Actual chooser selects Bigger and restores Normal.
    run(['Left','Return','Return','Down','Return','SCREEN '+str(out/'font-size-normal.bmp'),'Down','Return','SCREEN '+str(out/'font-size-bigger.bmp')])
    assert ET.parse(settings).getroot().findtext('fontSize')=='bigger'
    run(['Left','Return','Return','Down','Return','Up','Return'])
    assert ET.parse(settings).getroot().findtext('fontSize')=='normal'
    for width,height in [(480,320),(640,480),(960,544),(1280,720),(1920,1152)]:
        for mode in ('normal','bigger'):
            tree=ET.parse(settings);tree.getroot().find('fontSize').text=mode;tree.write(settings)
            path=out/f'last-played-{width}x{height}-{mode}.bmp'
            run(['Return','WAIT','SCREEN '+str(out/f'system-games-{width}x{height}-{mode}.bmp'),'Escape','Right','Right','Return','WAIT','SCREEN '+str(path)],width,height)
            assert ET.parse(settings).getroot().findtext('fontSize')==mode
            for capture in (path,out/f'system-games-{width}x{height}-{mode}.bmp'):
                data=capture.read_bytes();offset=struct.unpack_from('<I',data,10)[0];w,h=struct.unpack_from('<ii',data,18)
                assert w==width and abs(h)==height,'Requested viewport was not rendered'
                stride=w*4;blue=[]
                for y in range(abs(h)):
                    line=offset+(abs(h)-1-y if h>0 else y)*stride
                    for x in range(w//2):
                        b,g,r=data[line+x*4:line+x*4+3]
                        if b>70 and b>g and b>2*r:blue.append(y)
                assert blue and min(blue)<height*.2 and max(blue)<height*.85,'Cover failed to use the header-free content region'
print('Responsive typography UI PASS: chooser/save/restart, normal+bigger at 480/640/960/1280/1920; Last Played previews')
