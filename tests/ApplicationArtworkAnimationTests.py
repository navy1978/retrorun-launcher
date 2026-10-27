"""Real 640x480 UI: selected art animates, Systems and Tools animate; covered/OFF remain static."""
import os,sys,tempfile,subprocess,shutil,struct
from pathlib import Path
launcher,probe=map(Path,sys.argv[1:])

def crop(file,left=335,top=90,width=260,height=270):
    data=file.read_bytes();offset=struct.unpack_from('<I',data,10)[0];w,h=struct.unpack_from('<ii',data,18);bits=struct.unpack_from('<H',data,28)[0]
    assert (w,abs(h),bits)==(640,480,32)
    stride=((w*bits+31)//32)*4
    return b''.join(data[offset+(abs(h)-1-y if h>0 else y)*stride+left*4:offset+(abs(h)-1-y if h>0 else y)*stride+(left+width)*4] for y in range(top,top+height))

with tempfile.TemporaryDirectory(prefix='rr-artwork-animation-ui-') as temporary:
    root=Path(temporary);binary=root/'retrorun-launcher';shutil.copy2(launcher,binary)
    (root/'resources').symlink_to(launcher.parent/'resources',target_is_directory=True)
    (root/'roms').mkdir();(root/'roms/fixture.gb').write_bytes(b'owned fixture')
    (root/'systems.xml').write_text('<systemList><system><name>gb</name><path>'+str(root/'roms')+'</path><extension>.gb</extension><command>/bin/true %ROM%</command></system></systemList>')
    commands=['SCREEN system-a.bmp','SCREEN system-b.bmp','Left','SCREEN tools-a.bmp','SCREEN tools-b.bmp','F1','SCREEN covered-a.bmp','SCREEN covered-b.bmp','Escape','SCREEN resumed-a.bmp','SCREEN resumed-b.bmp']+['Down']*5+['SCREEN final-backup.bmp']
    script=root/'script';script.write_text('\n'.join('SCREEN '+str(root/c[7:]) if c.startswith('SCREEN ') else c for c in commands)+'\n')
    env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_RENDER_DRIVER='software',SDL_AUDIODRIVER='dummy',LD_PRELOAD=str(probe),RETRORUN_UI_SCRIPT=str(script),XDG_CACHE_HOME=str(root/'cache'),RETRORUN_FORBID_SYSTEM_ACTIONS=str(root/'power-command'))
    def run(enabled):
        (root/'launcher.xml').write_text('<launcher><sleepMinutes>0</sleepMinutes><uiSounds>false</uiSounds><systemAnimations>false</systemAnimations><uiAnimations>'+str(enabled).lower()+'</uiAnimations><systemTransition>none</systemTransition></launcher>')
        result=subprocess.run([str(binary),str(root/'systems.xml')],env=env,capture_output=True,text=True,timeout=20)
        assert result.returncode==0,(result.stdout,result.stderr)
        assert not (root/'power-command').exists()
    run(True)
    assert crop(root/'system-a.bmp')!=crop(root/'system-b.bmp'),'Systems artwork did not animate'
    assert crop(root/'tools-a.bmp')!=crop(root/'tools-b.bmp'),'Tools artwork did not animate'
    assert crop(root/'covered-a.bmp')==crop(root/'covered-b.bmp'),'Covered artwork kept animating'
    assert crop(root/'resumed-a.bmp')!=crop(root/'resumed-b.bmp'),'Closing modal did not resume animation'
    selected=crop(root/'final-backup.bmp',left=0,top=36,width=313,height=375)
    if os.environ.get('RETRORUN_PREVIEW_DIR'):
        output=Path(os.environ['RETRORUN_PREVIEW_DIR']);output.mkdir(parents=True,exist_ok=True)
        shutil.copy2(root/'final-backup.bmp',output/'animated-tools-backup.bmp')
    run(False)
    assert crop(root/'system-a.bmp')==crop(root/'system-b.bmp'),'Systems OFF kept animating'
    assert crop(root/'tools-a.bmp')==crop(root/'tools-b.bmp'),'OFF kept breathing/scanning'
    assert crop(root/'resumed-a.bmp')==crop(root/'resumed-b.bmp'),'OFF resumed animation'
    assert selected==crop(root/'final-backup.bmp',left=0,top=36,width=313,height=375),'Animation changed navigation/selected row'
    import xml.etree.ElementTree as ET
    (root/'launcher.xml').write_text('<launcher><sleepMinutes>0</sleepMinutes><uiSounds>false</uiSounds><systemAnimations>false</systemAnimations><uiAnimations>true</uiAnimations></launcher>')
    script.write_text('\n'.join(['Left','Return','Return','Up','Up','Return','Escape','Escape','Escape','SCREEN '+str(root/'switch-a.bmp'),'SCREEN '+str(root/'switch-b.bmp')])+'\n')
    result=subprocess.run([str(binary),str(root/'systems.xml')],env=env,capture_output=True,text=True,timeout=20)
    assert result.returncode==0,(result.stdout,result.stderr)
    saved=ET.parse(root/'launcher.xml').getroot()
    assert saved.findtext('uiAnimations')=='false' and saved.findtext('systemAnimations')=='false','Artwork toggle changed unrelated animations'
    assert crop(root/'switch-a.bmp')==crop(root/'switch-b.bmp'),'Applied OFF still animates'
    result=subprocess.run([str(binary),str(root/'systems.xml')],env=env,capture_output=True,text=True,timeout=20)
    assert result.returncode==0,(result.stdout,result.stderr)
    assert ET.parse(root/'launcher.xml').getroot().findtext('uiAnimations')=='true','Reopened setting did not toggle persisted value'
print('640x480 application: selected preview animates; Systems animated, covered and OFF static; modal resume and list navigation passed')
