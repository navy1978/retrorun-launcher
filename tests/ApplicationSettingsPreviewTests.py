"""Grouped settings and non-destructive palette previews through the real UI."""
import os, pathlib, shutil, struct, subprocess, sys, tempfile
import xml.etree.ElementTree as ET
launcher, probe = map(pathlib.Path, sys.argv[1:])
with tempfile.TemporaryDirectory(prefix='retrorun-settings-preview-') as temporary:
    root=pathlib.Path(temporary); binary=root/'retrorun-launcher';shutil.copy2(launcher,binary)
    (root/'resources').symlink_to(launcher.parent/'resources',target_is_directory=True)
    (root/'roms').mkdir();(root/'roms/test.gb').write_bytes(b'owned fixture')
    (root/'systems.xml').write_text('<systemList><system><name>gb</name><path>'+str(root/'roms')+'</path><extension>.gb</extension><command>/bin/true %ROM%</command></system></systemList>')
    settings=root/'launcher.xml';settings.write_text('<launcher><nativeTheme>default</nativeTheme><highContrast>false</highContrast><sleepMinutes>0</sleepMinutes><uiSounds>false</uiSounds><animationLevel>off</animationLevel></launcher>')
    def pixels(path):
        data=path.read_bytes();offset=struct.unpack_from('<I',data,10)[0];w,h=struct.unpack_from('<ii',data,18);bits=struct.unpack_from('<H',data,28)[0];stride=((w*bits+31)//32)*4
        return w,abs(h),[[tuple(data[offset+(abs(h)-1-y if h>0 else y)*stride+x*bits//8:offset+(abs(h)-1-y if h>0 else y)*stride+x*bits//8+3][::-1]) for x in range(w)] for y in range(abs(h))]
    for width,height in [(640,480),(480,320)]:
        folder=root/str(width);folder.mkdir()
        steps=['Left','Return','SCREEN root.bmp','Return','SCREEN appearance.bmp','Return','Down','Down','Down','Down','Return','SCREEN default.bmp','Up','Up','Up','SCREEN gameboy.bmp','Escape','Escape','Escape','SCREEN returned.bmp','Escape']
        script=folder/'steps';script.write_text('\n'.join('SCREEN '+str(folder/c[7:]) if c.startswith('SCREEN ') else c for c in steps)+'\n')
        env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_RENDER_DRIVER='software',SDL_AUDIODRIVER='dummy',LD_PRELOAD=str(probe),RETRORUN_UI_SCRIPT=str(script),RETRORUN_UI_WIDTH=str(width),RETRORUN_UI_HEIGHT=str(height),RETRORUN_FORBID_SYSTEM_ACTIONS=str(root/'forbidden'),XDG_CACHE_HOME=str(root/'cache'))
        result=subprocess.run([str(binary),str(root/'systems.xml')],env=env,capture_output=True,text=True,timeout=20)
        assert result.returncode==0,(width,result.stdout,result.stderr)
        if os.environ.get('RETRORUN_PREVIEW_DIR'):
            out=pathlib.Path(os.environ['RETRORUN_PREVIEW_DIR']);out.mkdir(parents=True,exist_ok=True)
            for image in folder.glob('*.bmp'):shutil.copy2(image,out/('settings-'+str(width)+'-'+image.name))
        xml=ET.parse(settings).getroot();assert xml.findtext('nativeTheme')=='default' and xml.findtext('highContrast')=='false','Browsing/cancelling applied a theme'
        assert not (root/'forbidden').exists(),'Navigation performed a system action'
        _,_,before=pixels(folder/'default.bmp');w,h,after=pixels(folder/'gameboy.bmp');assert (w,h)==(width,height)
        green=sum(after[y][x]==(155,188,15) for y in range(70,h-54) for x in range(w//2,w-12))
        assert green>200,(width,'LCD palette preview missing',green)
        assert after[0][0]==before[0][0],'Preview changed the applied palette'
        _,_,start=pixels(folder/'root.bmp');_,_,end=pixels(folder/'returned.bmp')
        assert start[h-54:h-36]==end[h-54:h-36],'Back lost settings location'
print('Grouped settings, cancel-safe theme preview and location verified at 640x480 and 480x320')
