"""Exercise actual Settings/audio navigation with an isolated mixer service stub."""
import os,sys,tempfile,pathlib,shutil,subprocess,json
launcher,probe=map(pathlib.Path,sys.argv[1:])
with tempfile.TemporaryDirectory(prefix='retrorun-audio-settings-') as temporary:
    root=pathlib.Path(temporary);binary=root/'retrorun-launcher';shutil.copy2(launcher,binary)
    (root/'resources').symlink_to(launcher.parent/'resources',target_is_directory=True)
    (root/'roms').mkdir()
    (root/'systems.xml').write_text('<systemList><system><name>gb</name><path>'+str(root/'roms')+'</path><extension>.gb</extension><command>/bin/true %ROM%</command></system></systemList>')
    original='<launcher><sleepMinutes>0</sleepMinutes><uiSounds>false</uiSounds><systemAnimations>false</systemAnimations><uiAnimations>false</uiAnimations></launcher>'
    (root/'launcher.xml').write_text(original)
    helper=root/'retrorun-system-service'
    helper.write_text('''#!/usr/bin/python3
import sys,os,json
from pathlib import Path
root=Path(os.environ['AUDIO_SETTINGS_TEST_ROOT']);args=dict(zip(sys.argv[1::2],sys.argv[2::2]))
with (root/'requests').open('a') as output:output.write(json.dumps(args)+'\\n')
state=root/'mock-volume';value=int(state.read_text()) if state.exists() else 60
if args['--operation']=='volume-set':value=int(args['--percent'])
if args['--operation']=='volume-enable':value=60 if args['--enabled']=='true' else 0
state.write_text(str(value))
print('<systemResult volume="%d" enabled="%s"/>'%(value,str(value>0).lower()))
''');helper.chmod(0o755)
    commands=['Left','Return']+['Down']*7+['Return','WAIT','SCREEN normal.bmp','Return','WAIT','SCREEN muted.bmp','Return','WAIT','Down','Return','Down','Return','WAIT','SCREEN volume.bmp','Escape','Return','WAIT','SCREEN reopened.bmp','Escape','Escape']
    script=root/'steps';script.write_text('\n'.join('SCREEN '+str(root/c[7:]) if c.startswith('SCREEN ') else c for c in commands)+'\n')
    env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_RENDER_DRIVER='software',SDL_AUDIODRIVER='dummy',LD_PRELOAD=str(probe),RETRORUN_UI_SCRIPT=str(script),XDG_CACHE_HOME=str(root/'cache'),AUDIO_SETTINGS_TEST_ROOT=str(root))
    result=subprocess.run([str(binary),str(root/'systems.xml')],env=env,capture_output=True,text=True,timeout=30)
    assert result.returncode==0,(result.stdout,result.stderr)
    calls=[json.loads(line) for line in (root/'requests').read_text().splitlines()]
    assert [c['--operation'] for c in calls]==['volume-status','volume-enable','volume-enable','volume-set','volume-status'],calls
    assert [c['--enabled'] for c in calls if c['--operation']=='volume-enable']==['false','true'],calls
    assert next(c for c in calls if c['--operation']=='volume-set')['--percent']=='65',calls
    assert (root/'launcher.xml').read_text()==original,'Device mixer changed UI sounds configuration'
    assert len(list(root.glob('*.bmp')))==4
    if os.environ.get('RETRORUN_FILE_PREVIEWS'):
        output=pathlib.Path(os.environ['RETRORUN_FILE_PREVIEWS']);output.mkdir(parents=True,exist_ok=True)
        for image in root.glob('*.bmp'):shutil.copy2(image,output/('audio-'+image.name))
print('640x480 Audio: status, mute/restore, exact volume, Back/reopen and independent UI sound setting passed')
