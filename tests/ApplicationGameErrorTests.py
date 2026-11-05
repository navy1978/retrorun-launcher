"""Persistent launch-failure dialog after resume; B restores the game list."""
import os,sys,tempfile,pathlib,shutil,subprocess
launcher,probe=map(pathlib.Path,sys.argv[1:])
with tempfile.TemporaryDirectory(prefix='rr-game-error-') as temporary:
 root=pathlib.Path(temporary);binary=root/'retrorun-launcher';shutil.copy2(launcher,binary);(root/'resources').symlink_to(launcher.parent/'resources',target_is_directory=True)
 rom=root/'Fixture.rom';rom.write_bytes(b'fixture')
 (root/'systems.xml').write_text(f'<systemList><system><name>fixture</name><path>{root}</path><extension>.rom</extension><command>/bin/true %ROM%</command></system></systemList>')
 (root/'launcher.xml').write_text('<launcher><uiSounds>false</uiSounds><sleepMinutes>0</sleepMinutes><uiAnimations>false</uiAnimations><systemAnimations>false</systemAnimations></launcher>')
 script=root/'steps';script.write_text('SCREEN '+str(root/'error.bmp')+'\nEscape\nSCREEN '+str(root/'back.bmp')+'\n')
 env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_AUDIODRIVER='dummy',SDL_RENDER_DRIVER='software',LD_PRELOAD=str(probe),RETRORUN_UI_SCRIPT=str(script),XDG_CACHE_HOME=str(root/'cache'))
 images=[]
 for code in ('67','69','-11','127'):
  result=subprocess.run([str(binary),str(root/'systems.xml'),'--resume','fixture',str(rom),'--game-error',code],env=env,capture_output=True,text=True,timeout=8)
  assert result.returncode==0,(result.stdout,result.stderr)
  assert (root/'error.bmp').read_bytes()!=(root/'back.bmp').read_bytes(),'Error dialog did not close with B'
  images.append((root/'error.bmp').read_bytes())
  if os.environ.get('RETRORUN_ERROR_PREVIEWS'):
   out=pathlib.Path(os.environ['RETRORUN_ERROR_PREVIEWS']);out.mkdir(exist_ok=True,parents=True);shutil.copy2(root/'error.bmp',out/('error-'+code+'.bmp'))
 assert len(set(images))==4,'Distinct errors did not produce distinct messages'
 for value in ('bad','256','-128'):
  result=subprocess.run([str(binary),str(root/'systems.xml'),'--game-error',value],env=env,capture_output=True,timeout=3);assert result.returncode==1
print('640x480 error messages for unreadable/rejected/crash/exec failures persist until B; malformed results rejected')
