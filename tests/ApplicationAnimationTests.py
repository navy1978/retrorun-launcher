"""Real SDL UI: mode persistence, hot-cover animation, rapid input and focus pause."""
import os,sys,tempfile,pathlib,shutil,subprocess,xml.etree.ElementTree as ET,struct,zlib
launcher,probe=map(lambda p:pathlib.Path(p).resolve(),sys.argv[1:3])
def png(path,w,h,color):
 def chunk(kind,data):return struct.pack('>I',len(data))+kind+data+struct.pack('>I',zlib.crc32(kind+data)&0xffffffff)
 path.write_bytes(b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>IIBBBBB',w,h,8,6,0,0,0))+chunk(b'IDAT',zlib.compress((b'\0'+bytes(color)*w)*h))+chunk(b'IEND',b''))
with tempfile.TemporaryDirectory(prefix='rr-ui-motion-') as temporary:
 root=pathlib.Path(temporary);binary=root/'retrorun-launcher';shutil.copy2(launcher,binary)
 for name in ['retrorun-core-manager','retrorun-launcher-session']:
  if (launcher.parent/name).exists():shutil.copy2(launcher.parent/name,root/name)
 (root/'resources').symlink_to(launcher.parent/'resources',target_is_directory=True)
 for system in ['gb','gba']:
  roms=root/system;roms.mkdir();games=ET.Element('gameList')
  for i in range(20):
   rom=roms/(f'{i:02}.gb');rom.write_bytes(b'Original animation fixture')
   game=ET.SubElement(games,'game');ET.SubElement(game,'path').text='./'+rom.name;ET.SubElement(game,'name').text=f'Game {i:02} — avventura 日本語'
   ET.SubElement(game,'developer').text='RetroRun fixture';ET.SubElement(game,'genre').text='Test'
   if i!=19:
    shape=[(120,180),(180,120),(128,128)][i%3];image=roms/(f'{i:02}.png');png(image,*shape,[(200,40,60,255),(30,140,210,255),(60,180,100,255)][i%3]);ET.SubElement(game,'image').text='./'+image.name
  ET.ElementTree(games).write(roms/'gamelist.xml',encoding='utf-8')
 (root/'systems.xml').write_text('<systemList>'+''.join(f'<system><name>{s}</name><fullname>{s}</fullname><path>{root/s}</path><extension>.gb</extension><command>/bin/true %ROM%</command></system>' for s in ['gb','gba'])+'</systemList>')
 (root/'launcher.xml').write_text('<launcher><animationLevel>full</animationLevel><uiSounds>false</uiSounds><uiAnimations>true</uiAnimations><sleepMinutes>0</sleepMinutes></launcher>')
 commands=['Return','PAUSE 500',*['Down']*4,*['Up']*2,'PAUSE 250','RATE 25','Down','COUNTERS start.txt','SCREEN cover-mid.bmp','COUNTERS middle.txt','PAUSE 220','SCREEN cover-end.bmp','RATE 20',*['Down']*17,'PAUSE 400','SCREEN rapid.bmp','FOCUS_LOST','SCREEN focus-before.bmp','PAUSE 350','SCREEN focus-after.bmp','FOCUS_GAINED','PAUSE 250','Escape','Down','SCREEN systems-mid.bmp','PAUSE 250','SCREEN systems-end.bmp','RATE 300','Left','RATE 25','Down','SCREEN tools-mid.bmp','PAUSE 350','SCREEN tools-end.bmp','Up','RATE 300','Return','Return','Return','SCREEN reduced.bmp','Return','SCREEN off.bmp','RATE 25','Return','PAUSE 120','SCREEN full.bmp','PAUSE 1650','SCREEN menu-light.bmp','PAUSE 650','SCREEN menu-rest.bmp','Escape','Escape']
 for i,c in enumerate(commands):
  if c.startswith(('SCREEN ','COUNTERS ')):kind,name=c.split(' ',1);commands[i]=kind+' '+str(root/name)
 script=root/'steps';script.write_text('\n'.join(commands)+'\n')
 env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_RENDER_DRIVER='software',SDL_AUDIODRIVER='dummy',LD_PRELOAD=str(probe),RETRORUN_UI_SCRIPT=str(script),XDG_CACHE_HOME=str(root/'cache'),RETRORUN_UI_PROFILE='1')
 result=subprocess.run([str(binary),str(root/'systems.xml')],env=env,capture_output=True,text=True,timeout=45)
 assert result.returncode==0,(result.stdout,result.stderr)
 assert (root/'start.txt').read_text()==(root/'middle.txt').read_text(),'Texture creation/upload during hot transition frames'
 assert (root/'cover-mid.bmp').read_bytes()!=(root/'cover-end.bmp').read_bytes(),'Incoming cover did not animate'
 assert (root/'focus-before.bmp').read_bytes()==(root/'focus-after.bmp').read_bytes(),'Hidden window kept animating'
 assert (root/'systems-mid.bmp').read_bytes()!=(root/'systems-end.bmp').read_bytes(),'System navigation did not animate'
 assert (root/'tools-mid.bmp').read_bytes()!=(root/'tools-end.bmp').read_bytes(),'Tools selection light did not animate'
 assert (root/'menu-light.bmp').read_bytes()!=(root/'menu-rest.bmp').read_bytes(),'Settings row idle light did not animate'
 settings=ET.parse(root/'launcher.xml').getroot();assert settings.findtext('animationLevel')=='full',ET.tostring(settings)
 assert (root/'reduced.bmp').read_bytes()!=(root/'off.bmp').read_bytes()!=(root/'full.bmp').read_bytes(),'Mode selector did not update'
 assert 'UI_PROFILE frames=' in result.stderr,result.stderr
 if os.environ.get('RETRORUN_ANIMATION_PREVIEWS'):
  out=pathlib.Path(os.environ['RETRORUN_ANIMATION_PREVIEWS']);out.mkdir(parents=True,exist_ok=True)
  for p in root.glob('*.bmp'):shutil.copy2(p,out/p.name)
  (out/'software-profile.txt').write_text(result.stderr)
print('Real UI motion, no hot-frame uploads, rapid navigation, focus pause and three persisted modes passed')
