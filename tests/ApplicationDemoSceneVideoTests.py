"""Demo Scene video uses the existing media player and returns without opening IPTV."""
import pathlib,tempfile,sys,shutil,subprocess,os,json,hashlib
launcher,worker,service,probe=map(lambda p:pathlib.Path(p).resolve(),sys.argv[1:5])
with tempfile.TemporaryDirectory(prefix='rr-demo-video-ui-') as tmp:
 root=pathlib.Path(tmp).resolve();folder=root/'demos/Video';folder.mkdir(parents=True);video=folder/'Own video.webm';video.write_bytes(b'Original nondecoded video fixture')
 (folder/'metadata.xml').write_text('<gameList><game><path>Own video.webm</path><name>Video fixture</name><developer>Original author</developer></game></gameList>')
 resources=root/'resources';resources.mkdir();(resources/'themes').symlink_to(launcher.parent/'resources/themes',target_is_directory=True);(resources/'demoscene').mkdir();(resources/'demoscene/catalog.json').write_text(json.dumps(dict(schema_version=1,catalog_version='original-video-fixture',games=[dict(id='remote-video',title='Remote video',system='demoscene',description='Original fixture only',developer='Fixture author',license='Unlicense',license_url='https://example.invalid/license',license_notice='Original fixture',source_url='https://example.invalid/source',download_url='https://example.invalid/video.avi',stream_url='https://example.invalid/video.avi',sha256=hashlib.sha256(b'fixture').hexdigest(),archive_type='none',install_mode='direct',launch_file='video.avi',version='1',download_bytes=7,max_unpacked_bytes=7,release_date='20070000000000',media_type='video')])))
 for path in [launcher,worker,service]:shutil.copy2(path,root/path.name)
 (root/'launcher.xml').write_text('<launcher><demoScenePath>'+str(root/'demos')+'</demoScenePath><sleepMinutes>0</sleepMinutes><uiSounds>false</uiSounds><animationLevel>off</animationLevel></launcher>')
 systems=root/'systems.xml';systems.write_text('<systemList><system><name>dos</name><path>'+str(root/'roms/dos')+'</path><extension>.exe</extension><command>/bin/false</command></system></systemList>')
 fake=root/'mpv';fake.write_text(r'''#!/usr/bin/python3
import sys,os,time,pathlib,socket,select,json
with open(os.environ['MEDIA_PLAYED'],'a') as log:log.write(sys.argv[-1]+'\n')
assert '--hwdec=no' in sys.argv and '--profile=sw-fast' in sys.argv and '--vo=drm' in sys.argv
path=next(a.split('=',1)[1] for a in sys.argv if a.startswith('--input-ipc-server='))
s=socket.socket(socket.AF_UNIX);s.bind(path);s.listen(1);c,_=s.accept();c.sendall(b'{"event":"playback-restart"}\n');pending=b'';until=time.monotonic()+20
with open(os.environ['MEDIA_COMMANDS'],'a') as log:
 while time.monotonic()<until:
  if not select.select([c],[],[],.04)[0]:continue
  chunk=c.recv(16384)
  if not chunk:break
  pending+=chunk
  while b'\n' in pending:
   line,pending=pending.split(b'\n',1)
   if line:log.write(line.decode()+'\n');log.flush()
''');fake.chmod(0o755)
 steps=root/'steps';steps.write_text('\n'.join(['Left','Left','Up','Up','Return','PAUSE 500','Return','PAUSE 200','Return','Left','Right','Up','Down','x','Escape','SCREEN '+str(root/'returned.bmp'),'Return','PAUSE 200','Escape','SCREEN '+str(root/'twice.bmp'),'Down','Return','SCREEN '+str(root/'stream-menu.bmp'),'Escape'])+'\n')
 env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_RENDER_DRIVER='software',SDL_AUDIODRIVER='dummy',LD_PRELOAD=str(probe),RETRORUN_UI_SCRIPT=str(steps),RETRORUN_MPV=str(fake),MEDIA_PLAYED=str(root/'played'),MEDIA_COMMANDS=str(root/'commands'),XDG_CACHE_HOME=str(root/'cache'))
 result=subprocess.run([str(root/'retrorun-launcher'),str(systems)],env=env,capture_output=True,text=True,timeout=30);assert result.returncode==0,(result.stdout,result.stderr)
 assert (root/'played').read_text().splitlines()==[str(video)]*2,(result.stdout,result.stderr)
 assert not (root/'demos/Free Games').exists(),'Browsing installed content without a request'
 commands=(root/'commands').read_text();assert 'seek' in commands and 'video-aspect-override' in commands and 'cycle' in commands and 'volume' in commands,commands
 assert 'loadfile' not in commands,'Standalone demo changed IPTV channel'
 assert result.stdout.count('Media playback ended')==2 and (root/'returned.bmp').exists() and (root/'twice.bmp').exists(),result.stdout
 assert 'Releasing launcher process' not in result.stdout,'Video was passed to a DOS core'
 if os.environ.get('RETRORUN_DEMOSCENE_PREVIEWS'):
  out=pathlib.Path(os.environ['RETRORUN_DEMOSCENE_PREVIEWS']);out.mkdir(parents=True,exist_ok=True);shutil.copy2(root/'returned.bmp',out/'video-return.bmp')
print('Demo video standalone playback, pause/seek/volume/aspect, repeat and return passed')
