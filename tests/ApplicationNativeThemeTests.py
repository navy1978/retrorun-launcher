"""Native theme changes apply through the real UI and existing atomic settings."""
import os,sys,tempfile,pathlib,shutil,subprocess,json,struct
launcher,probe=map(pathlib.Path,sys.argv[1:])
with tempfile.TemporaryDirectory(prefix='retrorun-native-theme-ui-') as temporary:
    root=pathlib.Path(temporary);binary=root/'retrorun-launcher';shutil.copy2(launcher,binary)
    (root/'resources').symlink_to(launcher.parent/'resources',target_is_directory=True)
    (root/'roms').mkdir();(root/'roms/fixture.gb').write_bytes(b'owned fixture')
    (root/'systems.xml').write_text('<systemList><system><name>gb</name><path>'+str(root/'roms')+'</path><extension>.gb</extension><command>/bin/true %ROM%</command></system></systemList>')
    settings=root/'launcher.xml';settings.write_text('<launcher><sleepMinutes>0</sleepMinutes><highContrast>false</highContrast><uiSounds>false</uiSounds><systemAnimations>false</systemAnimations><uiAnimations>false</uiAnimations><future>retained</future></launcher>')
    theme=root/'themes/test/theme.xml';theme.parent.mkdir(parents=True)
    fonts=[pathlib.Path('/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf'),pathlib.Path('/System/Library/Fonts/Supplemental/Arial.ttf')]
    font=next(path for path in fonts if path.is_file());(theme.parent/'fonts').mkdir();shutil.copyfile(font,theme.parent/'fonts/main.ttf')
    theme.write_text('<theme version="1" name="Test palette"><colors background="#051219" panel="#07141B" overlay="#06131A"/><typography font="fonts/main.ttf" menu="22" secondary="18"/><layout contentInset="0.09" rowGap="4"/></theme>')
    # Tools -> Settings -> Theme -> native theme entry -> native chooser -> test palette.
    commands=['Left','Return','Return','Up','Up','Return','SCREEN default.bmp','Down','Down','Down','Return','Left','Return','SCREEN applied.bmp','Escape','Down','Down','Return','Down','Down','Down','Down','Down','Down','Down','Return','SCREEN contrast.bmp','Return','SCREEN restored.bmp','Escape','Escape']
    script=root/'steps';script.write_text('\n'.join('SCREEN '+str(root/c[7:]) if c.startswith('SCREEN ') else c for c in commands)+'\n')
    env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_RENDER_DRIVER='software',SDL_AUDIODRIVER='dummy',LD_PRELOAD=str(probe),RETRORUN_UI_SCRIPT=str(script),XDG_CACHE_HOME=str(root/'cache'),RETRORUN_FORBID_SYSTEM_ACTIONS=str(root/'power-command'))
    result=subprocess.run([str(binary),str(root/'systems.xml')],env=env,capture_output=True,text=True,timeout=20)
    assert result.returncode==0,(result.stdout,result.stderr)
    import xml.etree.ElementTree as ET
    xml=ET.parse(settings).getroot();assert xml.findtext('nativeTheme')=='test',settings.read_text()
    assert xml.findtext('future')=='retained' and xml.findtext('uiSounds')=='false'
    assert not (root/'power-command').exists()
    def pixel(file):
        data=file.read_bytes();offset=struct.unpack_from('<I',data,10)[0];return tuple(data[offset:offset+3][::-1])
    assert pixel(root/'default.bmp')==(7,4,5),pixel(root/'default.bmp')
    assert pixel(root/'applied.bmp')==(6,19,26),pixel(root/'applied.bmp')
    # Restart must load the saved manifest before presenting the first screen.
    script.write_text('SCREEN '+str(root/'reopened.bmp')+'\n')
    result=subprocess.run([str(binary),str(root/'systems.xml')],env=env,capture_output=True,text=True,timeout=10)
    assert result.returncode==0 and pixel(root/'reopened.bmp')==(6,19,26),(result.stderr,pixel(root/'reopened.bmp'))
    assert pixel(root/'contrast.bmp')!=pixel(root/'applied.bmp'),'Contrast did not affect the displayed palette'
    assert pixel(root/'restored.bmp')==pixel(root/'applied.bmp'),'Disabling contrast failed to restore the palette'
    assert ET.parse(settings).getroot().findtext('highContrast')=='false'
    # Retired adapter preferences resolve to Red Neon without exposing a dead choice.
    tree=ET.parse(settings);tree.getroot().find('nativeTheme').text='art-book-water-native';tree.write(settings)
    script.write_text('THEME '+str(root/'frontend-theme.txt')+'\n')
    result=subprocess.run([str(binary),str(root/'systems.xml')],env=env,capture_output=True,text=True,timeout=10)
    assert result.returncode==0 and (root/'frontend-theme.txt').read_text()=='retrorun'
    # Bundled neon variants reuse the default artwork, but differ immediately
    # after startup; switching them does not require duplicate PNG resources.
    variants=[]
    for variant in ['default','amber','gameboy','neon-blue','neon-green','outrun','pipboy','black-white']:
        tree=ET.parse(settings);node=tree.getroot().find('nativeTheme');node.text=variant;tree.write(settings)
        script.write_text('SCREEN '+str(root/(variant+'.bmp'))+'\nTHEME '+str(root/'frontend-theme.txt')+'\n')
        result=subprocess.run([str(binary),str(root/'systems.xml')],env=env,capture_output=True,text=True,timeout=10)
        assert result.returncode==0,(variant,result.stderr)
        assert ET.parse(settings).getroot().findtext('nativeTheme')==variant
        assert (root/'frontend-theme.txt').read_text()=={'neon-blue':'retrorun-blue','neon-green':'retrorun-green','amber':'amber','gameboy':'gameboy','outrun':'outrun','pipboy':'pipboy','black-white':'black-white'}.get(variant,'retrorun'),'Frontend theme environment not synchronized'
        variants.append((root/(variant+'.bmp')).read_bytes())
    assert len(set(variants))==7,'Bundled themes did not all render distinct palettes'
    # Real confirmation, independent FE choice, cancel without persistence,
    # global settings and static screen effects through the same shared menus.
    def run_steps(commands):
        script.write_text('\n'.join('SCREEN '+str(root/c[7:]) if c.startswith('SCREEN ') else c for c in commands)+'\n')
        result=subprocess.run([str(binary),str(root/'systems.xml')],env=env,capture_output=True,text=True,timeout=25)
        assert result.returncode==0,(result.stdout,result.stderr)
    tree=ET.parse(settings);tree.getroot().find('nativeTheme').text='default';tree.write(settings)
    picker=['Left','Return','Return','Up','Up','Return']
    before=settings.read_bytes()
    run_steps(picker+['Down','Return','SCREEN confirmation.bmp','Escape','Escape','Escape'])
    assert settings.read_bytes()==before,'Backing out of the second picker must preserve both themes'
    run_steps(picker+['Down','Return','Escape','Down','Return','THEME '+str(root/'frontend-theme.txt')])
    xml=ET.parse(settings).getroot()
    assert xml.findtext('nativeTheme')=='outrun' and xml.findtext('frontendTheme')=='gameboy',settings.read_text()
    assert (root/'frontend-theme.txt').read_text()=='gameboy'
    (root/'retrorun-core-manager').symlink_to(launcher.parent/'retrorun-core-manager')
    # Tools -> Settings -> System -> RetroRun FE -> Theme -> Same as launcher.
    global_menu=['Left','Return','Down','Down','Return','Down','Down','Down','Down','Return']
    run_steps(global_menu+['Return','Up','Up','Return','THEME '+str(root/'frontend-theme.txt'),'Down','Return','Down','Down','Return'])
    assert ET.parse(settings).getroot().findtext('frontendTheme')=='follow'
    assert (root/'frontend-theme.txt').read_text()=='outrun'
    profiles=ET.parse(root/'retrorun-profiles.xml').getroot()
    assert profiles.find("global/setting[@key='retrorun_aspect_ratio']").get('value')=='4:3'
    run_steps(['Left','Return','Return','Return','Down','Down','Down','Down','Return','Down','Return','SCREEN scanlines.bmp','Down','Return','SCREEN crt.bmp','Up','Up','Return','SCREEN effect-off.bmp'])
    assert ET.parse(settings).getroot().findtext('screenEffect')=='off'
    assert len({(root/name).read_bytes() for name in ['scanlines.bmp','crt.bmp','effect-off.bmp']})==3
    # Location is independent of content and remains distinct on empty subsections.
    steps=['Right','Right','SCREEN activity-root.bmp','Return','SCREEN last-played-empty.bmp','Escape','Down','Return','SCREEN screenshots-empty.bmp','Escape','SCREEN activity-return.bmp']
    script.write_text('\n'.join('SCREEN '+str(root/c[7:]) if c.startswith('SCREEN ') else c for c in steps)+'\n')
    result=subprocess.run([str(binary),str(root/'systems.xml')],env=env,capture_output=True,text=True,timeout=15)
    assert result.returncode==0,result.stderr
    def location_pixels(name):
        data=(root/name).read_bytes();offset=struct.unpack_from('<I',data,10)[0];w,h=struct.unpack_from('<ii',data,18);bits=struct.unpack_from('<H',data,28)[0];stride=((w*bits+31)//32)*4
        return b''.join(data[offset+(abs(h)-1-y if h>0 else y)*stride:offset+(abs(h)-1-y if h>0 else y)*stride+w*bits//8] for y in range(abs(h)-54,abs(h)-36))
    locations=[location_pixels(n) for n in ['activity-root.bmp','last-played-empty.bmp','screenshots-empty.bmp']]
    assert len(set(locations))==3,'Empty subsections lost their distinct location'
    assert locations[0]==location_pixels('activity-return.bmp'),'Returning to Activity retained a stale subsection'
    if os.environ.get('RETRORUN_PREVIEW_DIR'):
        output=pathlib.Path(os.environ['RETRORUN_PREVIEW_DIR']);output.mkdir(parents=True,exist_ok=True)
        for file in root.glob('*.bmp'):shutil.copy2(file,output/('native-theme-'+file.name))
print('640x480 native theme UI: focus/apply, immediate palette/custom font/layout, atomic persistence, unchanged other settings, restart')
