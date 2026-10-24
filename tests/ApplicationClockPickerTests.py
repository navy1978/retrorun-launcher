"""Drive the real menu-to-backend path; no system time or power command allowed."""
import os,sys,tempfile,pathlib,shutil,subprocess,json
launcher,probe=map(pathlib.Path,sys.argv[1:])
with tempfile.TemporaryDirectory(prefix='retrorun-clock-picker-') as temporary:
    root=pathlib.Path(temporary);binary=root/'retrorun-launcher';shutil.copy2(launcher,binary)
    (root/'resources').symlink_to(launcher.parent/'resources',target_is_directory=True)
    (root/'roms').mkdir()
    (root/'systems.xml').write_text('<systemList><system><name>gb</name><path>'+str(root/'roms')+'</path><extension>.gb</extension><command>/bin/true %ROM%</command></system></systemList>')
    (root/'launcher.xml').write_text('<launcher><sleepMinutes>0</sleepMinutes><uiSounds>false</uiSounds><systemAnimations>false</systemAnimations><uiAnimations>false</uiAnimations></launcher>')
    helper=root/'retrorun-system-service'
    helper.write_text('''#!/usr/bin/python3
import sys,os,json
from pathlib import Path
root=Path(os.environ['CLOCK_PICKER_TEST_ROOT']);args=dict(zip(sys.argv[1::2],sys.argv[2::2]))
with (root/'requests').open('a') as output:output.write(json.dumps(args)+'\\n')
if args['--operation']=='clock-set':(root/'applied').write_text(args['--datetime'])
print('<systemResult supported="true" automatic="false" local="2026-10-23 20:15"/>')
''');helper.chmod(0o755)
    commands=['Left','Return']+['Down']*5+['Return','Up','Return']
    # B cancels the editor. A on the question defaults to Cancel. Neither applies.
    commands+=['Down','Return','Escape','Down','Return','Return','Return']
    # A from picker must OPEN CONFIRMATION; only explicit left/accept applies.
    commands+=['Down','Return','Up','Return','SCREEN question.bmp','Left','Return','SCREEN applied.bmp','Escape','Escape']
    script=root/'steps';script.write_text('\n'.join('SCREEN '+str(root/c[7:]) if c.startswith('SCREEN ') else c for c in commands)+'\n')
    env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_RENDER_DRIVER='software',SDL_AUDIODRIVER='dummy',LD_PRELOAD=str(probe),RETRORUN_UI_SCRIPT=str(script),XDG_CACHE_HOME=str(root/'cache'),CLOCK_PICKER_TEST_ROOT=str(root),RETRORUN_FORBID_SYSTEM_ACTIONS=str(root/'power-command'))
    result=subprocess.run([str(binary),str(root/'systems.xml')],env=env,capture_output=True,text=True,timeout=30)
    assert result.returncode==0,(result.stdout,result.stderr)
    assert not (root/'power-command').exists(),'Clock editor reached a device power command'
    calls=[json.loads(line) for line in (root/'requests').read_text().splitlines()]
    sets=[call for call in calls if call['--operation']=='clock-set']
    assert len(sets)==1,(calls,result.stdout,result.stderr)
    assert sets[0]['--datetime']=='2026-10-24 20:15',sets
    assert (root/'applied').read_text()=='2026-10-24 20:15'
print('Actual clock picker: edit -> A -> confirmation -> explicit apply; B/Cancel never apply; no power actions')
