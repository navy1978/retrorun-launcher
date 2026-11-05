"""Actual 640x480 controller setup, XMLTV import, details and disabled fallback."""
import datetime,os,pathlib,shutil,subprocess,sys,tempfile
launcher,probe,service=map(pathlib.Path,sys.argv[1:])
with tempfile.TemporaryDirectory(prefix='rr-epg-ui-') as tmp:
 root=pathlib.Path(tmp);games=root/'games';(games/'media').mkdir(parents=True)
 (games/'media/Fixture.m3u').write_text('#EXTM3U\n#EXTINF:-1 tvg-id="fixture" tvg-name="Fixture Channel",Fixture Channel\nhttps://example.invalid/live\n')
 now=datetime.datetime.now(datetime.timezone.utc);stamp=lambda hours:(now+datetime.timedelta(hours=hours)).strftime('%Y%m%d%H%M%S +0000')
 guide=root/'guide.xml';guide.write_text(f'<tv><channel id="fixture"><display-name>Fixture Channel</display-name></channel><programme channel="fixture" start="{stamp(-1)}" stop="{stamp(1)}"><title>Current fixture</title><desc>A readable programme description</desc></programme><programme channel="fixture" start="{stamp(1)}" stop="{stamp(2)}"><title>Next fixture</title></programme></tv>')
 binary=root/'retrorun-launcher';shutil.copy2(launcher,binary);shutil.copy2(service,root/'retrorun-system-service.real');(root/'resources').symlink_to(launcher.parent/'resources',target_is_directory=True)
 # Delay the background worker: returning to the list must not cancel refresh.
 wrapper=root/'retrorun-system-service'
 wrapper.write_text("#!/usr/bin/python3\nimport os,sys,time\nif 'media-epg-refresh' in sys.argv:time.sleep(3)\nos.execv(sys.argv[0]+'.real',[sys.argv[0]+'.real',*sys.argv[1:]])\n");wrapper.chmod(0o755)
 (root/'launcher.xml').write_text('<launcher><sleepMinutes>0</sleepMinutes><uiSounds>false</uiSounds><uiAnimations>false</uiAnimations><systemAnimations>false</systemAnimations></launcher>')
 (root/'systems.xml').write_text('<systemList><system><name>fixture</name><path>'+str(games)+'</path><extension>.dummy</extension><command>/bin/true %ROM%</command></system></systemList>')
 commands=['Left','Down','Down','Down','Return','WAIT','Return','Down','Return','Escape','Return','WAIT','Down','Return']+['Down']*4+['Return','WAIT','Down','Return','SCREEN sources.bmp','Return',*['TEXT '+str(guide)[i:i+24] for i in range(0,len(str(guide)),24)],'ACCEPT']+['WAIT']*12+['SCREEN settings.bmp','Escape','Return','WAIT','Return']+['WAIT']*8+['SCREEN channels.bmp','x','SCREEN programme.bmp','Escape','Escape','Escape']+['Down']*4+['Return','WAIT','Return']+['WAIT']*3+['Escape','Return','WAIT','Return','x','SCREEN no-guide.bmp']
 script=root/'steps';script.write_text('\n'.join('SCREEN '+str(root/c[7:]) if c.startswith('SCREEN ') else c for c in commands)+'\n')
 env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_RENDER_DRIVER='software',SDL_AUDIODRIVER='dummy',LD_PRELOAD=str(probe),RETRORUN_UI_SCRIPT=str(script),XDG_CACHE_HOME=str(root/'cache'))
 p=subprocess.run([str(binary),str(root/'systems.xml')],env=env,capture_output=True,text=True,timeout=35)
 assert p.returncode==0,(p.stdout,p.stderr)
 import xml.etree.ElementTree as ET
 item=ET.parse(root/'media/playlists.xml').getroot().find('playlist');assert item.get('epgSource')==str(guide) and item.get('epgEnabled')=='false',ET.tostring(item)
 assert 'IPTV EPG: loaded 1 channels' in p.stdout,(p.stdout,p.stderr)
 assert (root/'programme.bmp').read_bytes()!=(root/'no-guide.bmp').read_bytes(),'Enabled/disabled guide did not change presentation'
 for image in root.glob('*.bmp'):
  assert image.stat().st_size>640*480*3
  if os.environ.get('RETRORUN_EPG_PREVIEWS'):
   out=pathlib.Path(os.environ['RETRORUN_EPG_PREVIEWS']);out.mkdir(parents=True,exist_ok=True);shutil.copy2(image,out/image.name)
print('640x480 EPG source keyboard/enabled state/async cache/channel now-next/details/disabled fallback passed')
