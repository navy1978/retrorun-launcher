"""640x480 real menu/service/catalog with fake external player; no network."""
import pathlib,tempfile,sys,shutil,subprocess,os
launcher,probe,service=map(pathlib.Path,sys.argv[1:])
with tempfile.TemporaryDirectory(prefix='rr-media-ui-') as tmp:
 root=pathlib.Path(tmp);games=root/'games';(games/'media').mkdir(parents=True)
 (games/'media/Fixture.m3u').write_text('#EXTM3U\n'+''.join(f'#EXTINF:-1 group-title="Group",Channel {i}\nhttps://example.test/{i}\n' for i in range(103)))
 binary=root/'retrorun-launcher';shutil.copy2(launcher,binary);shutil.copy2(service,root/'retrorun-system-service');(root/'resources').symlink_to(launcher.parent/'resources',target_is_directory=True)
 (root/'launcher.xml').write_text('<launcher><sleepMinutes>0</sleepMinutes><uiSounds>false</uiSounds><uiAnimations>false</uiAnimations><systemAnimations>false</systemAnimations></launcher>')
 (root/'systems.xml').write_text('<systemList><system><name>fixture</name><path>'+str(games)+'</path><extension>.dummy</extension><command>/bin/true %ROM%</command></system></systemList>')
 fake=root/'mpv';fake.write_text('#!/usr/bin/python3\nimport sys,os,time,pathlib\npathlib.Path(os.environ["MEDIA_PLAYED"]).write_text(sys.argv[-1])\ntime.sleep(0.7)\n');fake.chmod(0o755)
 commands=['Left','Up','Return','WAIT','SCREEN home.bmp','Down','Return','SCREEN import-help.bmp','Escape','Return','WAIT','Down','Return','SCREEN manage.bmp','Return','WAIT','Return','PageDown','Down','SCREEN before.bmp','Return']+['WAIT']*5+['SCREEN after.bmp','Escape','Escape','Escape']
 steps=root/'steps';steps.write_text('\n'.join('SCREEN '+str(root/c[7:]) if c.startswith('SCREEN ') else c for c in commands)+'\n')
 env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_RENDER_DRIVER='software',SDL_AUDIODRIVER='dummy',LD_PRELOAD=str(probe),RETRORUN_UI_SCRIPT=str(steps),RETRORUN_MPV=str(fake),MEDIA_PLAYED=str(root/'played'),XDG_CACHE_HOME=str(root/'cache'))
 result=subprocess.run([str(binary),str(root/'systems.xml')],env=env,text=True,capture_output=True,timeout=35)
 assert result.returncode==0,(result.stdout,result.stderr)
 assert (root/'played').read_text()=='https://example.test/26',result.stdout
 assert (root/'before.bmp').read_bytes()==(root/'after.bmp').read_bytes(),'Playback did not restore identical list/selection'
 if os.environ.get('RETRORUN_FILE_PREVIEWS'):
  out=pathlib.Path(os.environ['RETRORUN_FILE_PREVIEWS']);out.mkdir(parents=True,exist_ok=True)
  for image in root.glob('*.bmp'):shutil.copy2(image,out/('media-'+image.name))
print('Media gamepad import, groups, paging and exact state restoration passed at 640x480')
