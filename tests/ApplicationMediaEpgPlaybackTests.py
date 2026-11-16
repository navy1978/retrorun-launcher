"""A pending XMLTV refresh completes while an external player owns the display."""
import datetime,os,pathlib,shutil,subprocess,sys,tempfile
launcher,probe,service=map(pathlib.Path,sys.argv[1:])
with tempfile.TemporaryDirectory(prefix='rr-epg-playback-') as temporary:
 root=pathlib.Path(temporary);games=root/'games';(games/'media').mkdir(parents=True)
 (games/'media/Fixture.m3u').write_text('#EXTM3U\n#EXTINF:-1 tvg-id="fixture",Fixture Channel\nhttps://example.invalid/live\n')
 now=datetime.datetime.now(datetime.timezone.utc);stamp=lambda h:(now+datetime.timedelta(hours=h)).strftime('%Y%m%d%H%M%S +0000')
 guide=root/'guide.xml';guide.write_text(f'<tv><channel id="fixture"/><programme channel="fixture" start="{stamp(-1)}" stop="{stamp(1)}"><title>Background fixture</title><desc>Readable current programme details</desc></programme></tv>')
 binary=root/'retrorun-launcher';shutil.copy2(launcher,binary);shutil.copy2(service,root/'retrorun-system-service.real');(root/'resources').symlink_to(launcher.parent/'resources',target_is_directory=True)
 wrapper=root/'retrorun-system-service';wrapper.write_text("#!/usr/bin/python3\nimport os,sys,time\nif 'media-epg-refresh' in sys.argv:time.sleep(10)\nos.execv(sys.argv[0]+'.real',[sys.argv[0]+'.real',*sys.argv[1:]])\n");wrapper.chmod(0o755)
 (root/'launcher.xml').write_text('<launcher><sleepMinutes>0</sleepMinutes><uiSounds>false</uiSounds><uiAnimations>false</uiAnimations><systemAnimations>false</systemAnimations></launcher>')
 (root/'systems.xml').write_text(f'<systemList><system><name>fixture</name><path>{games}</path><extension>.dummy</extension><command>/bin/true %ROM%</command></system></systemList>')
 fake=root/'mpv';fake.write_text('''#!/usr/bin/python3
import sys,socket,time,select,json,os
path=next(a.split('=',1)[1] for a in sys.argv if a.startswith('--input-ipc-server='))
s=socket.socket(socket.AF_UNIX);s.bind(path);s.listen(1);c,_=s.accept();c.sendall(b'{"event":"playback-restart"}\\n');until=time.monotonic()+35;buffer=b''
while time.monotonic()<until:
 if select.select([c],[],[],.1)[0]:
  data=c.recv(16384)
  if not data:break
  buffer+=data
  while b'\\n' in buffer:
   line,buffer=buffer.split(b'\\n',1);value=json.loads(line)
   with open(os.environ['RR_MEDIA_COMMAND_LOG'],'a') as log:log.write(json.dumps(value)+'\\n')
   if value['command'][0]=='quit':sys.exit(0)
''');fake.chmod(0o755)
 commands=['Left','Left','Return','WAIT','Return','Down','Return','Escape','Return','WAIT','Down','Return',*['Down']*4,'Return','WAIT','Down','Return','Return',*['TEXT '+str(guide)[i:i+24] for i in range(0,len(str(guide)),24)],'ACCEPT','WAIT','Escape','Return','WAIT','Return','WAIT','Return',*['WAIT']*42,'PAD x','WAIT','PAD b','PAD back','PAD b','PAD_UP b','PAD_UP back','WAIT','PAD b','PAD back','PAD_UP back','WAIT','PAD b','Escape','WAIT']
 script=root/'steps';script.write_text('\n'.join(commands)+'\n')
 env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_RENDER_DRIVER='software',SDL_AUDIODRIVER='dummy',LD_PRELOAD=str(probe),RETRORUN_UI_SCRIPT=str(script),RETRORUN_MPV=str(fake),RR_MEDIA_COMMAND_LOG=str(root/'commands.jsonl'),XDG_CACHE_HOME=str(root/'cache'))
 result=subprocess.run([str(binary),str(root/'systems.xml')],env=env,capture_output=True,text=True,timeout=45)
 assert result.returncode==0,(result.stdout,result.stderr)
 log=result.stdout;start=log.index('Media playback started');loaded=log.index('IPTV EPG: loaded 1 channels');ended=log.index('Media playback ended')
 assert start<loaded<ended,log
 commands=(root/'commands.jsonl').read_text()
 assert 'Readable current programme details' in commands,'X did not open current programme details'
 assert 'VIDEO STATISTICS' in commands,'SELECT+B did not open statistics'
 assert 'PLAYBACK CONTROLS' in commands,'SELECT release did not open controls'
 assert commands.index('VIDEO STATISTICS')<commands.index('PLAYBACK CONTROLS'),'Chord incorrectly opened help before statistics'

print('EPG worker retained across playback; actual refreshed guide loaded before player exit')
