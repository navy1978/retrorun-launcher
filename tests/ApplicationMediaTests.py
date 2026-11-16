"""640x480 real menu/service/catalog with fake external player; no network."""
import pathlib,tempfile,sys,shutil,subprocess,os
launcher,probe,service=map(pathlib.Path,sys.argv[1:])
with tempfile.TemporaryDirectory(prefix='rr-media-ui-') as tmp:
 root=pathlib.Path(tmp);games=root/'games';(games/'media').mkdir(parents=True)
 (games/'media/Fixture.m3u').write_text('#EXTM3U\n'+''.join(f'#EXTINF:-1 group-title="Group",Channel {i}\nhttps://example.test/{i}\n' for i in range(103))+''.join(f'#EXTINF:-1 group-title="Aux {i}",Extra {i}\nhttps://example.test/aux/{i}\n' for i in range(40)))
 binary=root/'retrorun-launcher';shutil.copy2(launcher,binary);shutil.copy2(service,root/'retrorun-system-service');(root/'resources').symlink_to(launcher.parent/'resources',target_is_directory=True)
 (root/'launcher.xml').write_text('<launcher><sleepMinutes>0</sleepMinutes><uiSounds>false</uiSounds><uiAnimations>false</uiAnimations><systemAnimations>false</systemAnimations></launcher>')
 (root/'systems.xml').write_text('<systemList><system><name>fixture</name><path>'+str(games)+'</path><extension>.dummy</extension><command>/bin/true %ROM%</command></system></systemList>')
 fake=root/'mpv';fake.write_text(r'''#!/usr/bin/python3
import sys,os,time,pathlib,socket,select,json
with open(os.environ["MEDIA_PLAYED"],'a') as played:played.write(sys.argv[-1]+'\n')
path=next(a.split('=',1)[1] for a in sys.argv if a.startswith('--input-ipc-server='))
s=socket.socket(socket.AF_UNIX);s.bind(path);s.listen(1);c,_=s.accept();pending=b''
c.sendall(b'{"event":"playback-restart"}\n');until=time.monotonic()+3.6
with open(os.environ["MEDIA_COMMANDS"],'a') as log:
 while time.monotonic()<until:
  if not select.select([c],[],[],.04)[0]:continue
  chunk=c.recv(16384)
  if not chunk:break
  pending+=chunk
  while b'\n' in pending:
   line,pending=pending.split(b'\n',1)
   if line:
    log.write(line.decode()+'\n');log.flush()
    if json.loads(line)['command'][0]=='loadfile':c.sendall(b'{"event":"end-file","reason":"stop"}\n{"event":"start-file"}\n{"event":"playback-restart"}\n')
''');fake.chmod(0o755)
 commands=['Left','Left','Return','WAIT','SCREEN home.bmp','Return','Down','Return','SCREEN import-help.bmp','Escape','Return','WAIT','Down','Return','SCREEN manage.bmp','Return','WAIT','Return','PageDown','Down','SCREEN before.bmp','Return']+['PAD back','PAD_UP back','PAD start','PAD back','PAD_UP back','PAD back','PAD_UP back','y','Up','Down']+['WAIT']*8+['SCREEN after.bmp','Escape']+['Down']*26+['Return','Down','Return','SCREEN next-group.bmp','Return','Up','Down']+['WAIT']*14+['Escape','Escape','Down','Down','Return','TEXT  renamed','ACCEPT','WAIT','WAIT','SCREEN renamed.bmp','Escape','Escape']
 steps=root/'steps';steps.write_text('\n'.join('SCREEN '+str(root/c[7:]) if c.startswith('SCREEN ') else c for c in commands)+'\n')
 env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_RENDER_DRIVER='software',SDL_AUDIODRIVER='dummy',LD_PRELOAD=str(probe),RETRORUN_UI_SCRIPT=str(steps),RETRORUN_MPV=str(fake),MEDIA_PLAYED=str(root/'played'),MEDIA_COMMANDS=str(root/'commands'),XDG_CACHE_HOME=str(root/'cache'))
 result=subprocess.run([str(binary),str(root/'systems.xml')],env=env,text=True,capture_output=True,timeout=45)
 assert result.returncode==0,(result.stdout,result.stderr)
 import json
 commands=[json.loads(line)['command'] for line in (root/'commands').read_text().splitlines()]
 assert [c[1] for c in commands if c[0]=='loadfile']==['https://example.test/27','https://example.test/26'],'Zapping/group boundary mismatch'
 assert any(c[:2]==['set_property','video-aspect-override'] for c in commands),'Y did not change aspect ratio'
 assert not any(c[0]=='cycle' and c[1]=='pause' for c in commands),'START/SELECT paused playback'
 overlays=[c[3] for c in commands if c[0]=='osd-overlay' and c[2]=='ass-events']
 assert any('PLAYBACK CONTROLS' in text for text in overlays),'SELECT did not open guide'
 guide=next(i for i,text in enumerate(overlays) if 'PLAYBACK CONTROLS' in text)
 assert any('PLAYBACK CONTROLS' not in text for text in overlays[guide+1:]),'START did not return to info'
 import xml.etree.ElementTree as ET
 assert ET.parse(root/'media/playlists.xml').getroot().find('playlist').get('name')=='Fixture renamed',ET.parse(root/'media/playlists.xml').getroot().find('playlist').get('name')
 assert (root/'played').read_text().splitlines()==['https://example.test/26','https://example.test/aux/23'],result.stdout
 assert (root/'before.bmp').read_bytes()==(root/'after.bmp').read_bytes(),'Playback did not restore identical list/selection'
 if os.environ.get('RETRORUN_FILE_PREVIEWS'):
  out=pathlib.Path(os.environ['RETRORUN_FILE_PREVIEWS']);out.mkdir(parents=True,exist_ok=True)
  for image in root.glob('*.bmp'):shutil.copy2(image,out/('media-'+image.name))
print('Media gamepad import, groups, paging and exact state restoration passed at 640x480')
