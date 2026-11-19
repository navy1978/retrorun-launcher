"""Real UI and supervisor: native argv/cwd, header-free list and return to Ports."""
import os,sys,tempfile,subprocess,shutil,json
from pathlib import Path
from xml.sax.saxutils import escape
launcher,probe=map(lambda p:Path(p).resolve(),sys.argv[1:])
with tempfile.TemporaryDirectory(prefix='rr-ports-ui-') as tmp:
 root=Path(tmp);ports=root/"Ports ' $()";ports.mkdir();report=root/'report';steps=root/'steps'
 script=ports/'Native fixture.sh';script.write_text('#!/bin/bash\nprintf "%s" "$PWD" > '+repr(str(report))+'\nprintf "%s\\n" "PAUSE 250" "SCREEN '+str(root/'resumed.bmp')+'" "Escape" "SCREEN '+str(root/'extra.bmp')+'" > "$RETRORUN_UI_SCRIPT"\n');script.chmod(0o700)
 (root/'ports.xml').write_text('<ports path="'+escape(str(ports),{'"':'&quot;'})+'"/>')
 (root/'launcher.xml').write_text('<launcher><nativeTheme>'+os.environ.get('RETRORUN_TEST_NATIVE_THEME','default')+'</nativeTheme><animationLevel>off</animationLevel><uiSounds>false</uiSounds><sleepMinutes>0</sleepMinutes></launcher>')
 (root/'systems.xml').write_text('<systemList/>')
 for name in ['retrorun-launcher','retrorun-launcher-session']:shutil.copy2(launcher.parent/name,root/name)
 (root/'resources').symlink_to(launcher.parent/'resources');(root/'retrorun-system-service').symlink_to(launcher.parent/'retrorun-system-service')
 steps.write_text('Left\nLeft\nUp\nSCREEN '+str(root/'ports-menu.bmp')+'\nReturn\nPAUSE 200\nSCREEN '+str(root/'ports.bmp')+'\nReturn\n')
 env=dict(os.environ,LD_PRELOAD=str(probe),RETRORUN_UI_SCRIPT=str(steps),SDL_VIDEODRIVER='dummy',SDL_RENDER_DRIVER='software',SDL_AUDIODRIVER='dummy',XDG_CACHE_HOME=str(root/'cache'))
 result=subprocess.run([str(root/'retrorun-launcher'),str(root/'systems.xml')],env=env,capture_output=True,text=True,timeout=25)
 assert result.returncode==0,(result.stdout,result.stderr)
 assert report.read_text()==str(ports.resolve()),(result.stdout,result.stderr)
 assert (root/'resumed.bmp').exists() and (root/'extra.bmp').exists(),'Ports resume failed'
 assert 'section=ports' in result.stdout,result.stdout
 script.unlink()
 steps.write_text('Left\nLeft\nUp\nReturn\nSCREEN '+str(root/'empty.bmp')+'\nf\nSCREEN '+str(root/'options.bmp')+'\nEscape\n')
 empty=subprocess.run([str(root/'retrorun-launcher'),str(root/'systems.xml')],env=env,capture_output=True,text=True,timeout=20)
 assert empty.returncode==0,(empty.stdout,empty.stderr)
 assert (root/'empty.bmp').read_bytes()!=(root/'options.bmp').read_bytes(),'Empty Ports must expose Options through X'
 if os.environ.get('RETRORUN_PORTS_PREVIEWS'):
  out=Path(os.environ['RETRORUN_PORTS_PREVIEWS']);out.mkdir(parents=True,exist_ok=True)
  for capture in root.glob('*.bmp'):shutil.copy2(capture,out/capture.name)
print('Ports UI, empty library Options, native launch and supervisor return PASS')
