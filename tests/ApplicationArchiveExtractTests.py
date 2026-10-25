"""Exercise the real controller extraction flow at 640x480."""
import os,pathlib,shutil,subprocess,sys,tempfile,zipfile
launcher,probe,service=map(pathlib.Path,sys.argv[1:])
with tempfile.TemporaryDirectory(prefix='rr-extract-ui-') as temporary:
 root=pathlib.Path(temporary);games=root/'games';games.mkdir()
 with zipfile.ZipFile(games/'example.zip','w',zipfile.ZIP_DEFLATED) as archive:archive.writestr('nested/example.txt','Synthetic extraction fixture')
 shutil.copy2(launcher,root/'retrorun-launcher');shutil.copy2(service,root/'retrorun-system-service')
 (root/'resources').symlink_to(launcher.parent/'resources',target_is_directory=True)
 (root/'launcher.xml').write_text('<launcher><sleepMinutes>0</sleepMinutes><uiSounds>false</uiSounds><uiAnimations>false</uiAnimations></launcher>')
 config=root/'systems.cfg';config.write_text('<systemList><system><name>gb</name><fullname>Game Boy</fullname><path>'+str(games)+'</path><extension>.gb</extension><command>/bin/true %ROM%</command></system></systemList>')
 script=root/'steps.txt';script.write_text('\n'.join(['Left']+['Down']*4+['Return','x','Return','ACCEPT','Left','Return','SCREEN '+str(root/'extracted.bmp')])+'\n')
 env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_RENDER_DRIVER='software',SDL_AUDIODRIVER='dummy',LD_PRELOAD=str(probe),RETRORUN_UI_SCRIPT=str(script),XDG_CACHE_HOME=str(root/'cache'))
 result=subprocess.run([str(root/'retrorun-launcher'),str(config)],env=env,capture_output=True,text=True,timeout=30)
 assert result.returncode==0,(result.stdout,result.stderr)
 assert (games/'example/nested/example.txt').read_text()=='Synthetic extraction fixture',(result.stdout,result.stderr)
 assert (games/'example.zip').is_file()
 assert (root/'extracted.bmp').stat().st_size>640*480*3
print('640x480 File Manager extraction keyboard/confirmation/service flow passed')
