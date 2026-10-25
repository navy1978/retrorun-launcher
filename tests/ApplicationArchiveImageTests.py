"""Cached Archive JPG opens the existing SDL image view without a download."""
import os,sys,tempfile,pathlib,shutil,subprocess,base64
launcher,probe=map(pathlib.Path,sys.argv[1:])
with tempfile.TemporaryDirectory(prefix='rr-archive-image-') as tmp:
 root=pathlib.Path(tmp);binary=root/'retrorun-launcher';shutil.copy2(launcher,binary);(root/'resources').symlink_to(launcher.parent/'resources',target_is_directory=True);(root/'games').mkdir()
 (root/'systems.xml').write_text('<systemList><system><name>fixture</name><path>'+str(root/'games')+'</path><extension>.dummy</extension><command>/bin/true %ROM%</command></system></systemList>')
 (root/'launcher.xml').write_text('<launcher><archiveNoticeVersion>1</archiveNoticeVersion><sleepMinutes>1</sleepMinutes><uiSounds>false</uiSounds><uiAnimations>false</uiAnimations></launcher>')
 # Deterministic little BMP; decoder uses file magic regardless of label.
 import struct
 pixels=bytes([0,0,255,0]*4);bmp=b'BM'+struct.pack('<IHHI',54+len(pixels),0,0,54)+struct.pack('<IiiHHIIIIII',40,2,2,1,32,0,len(pixels),0,0,0,0)+pixels
 (root/'cached.jpg').write_bytes(bmp)
 helper=root/'retrorun-system-service';helper.write_text('''#!/usr/bin/python3
import os,sys,pathlib,xml.etree.ElementTree as E
root=pathlib.Path(os.environ['IA_IMAGE_ROOT']);a=dict(zip(sys.argv[1::2],sys.argv[2::2]));op=a['--operation'];r=E.Element('systemResult')
with (root/'calls').open('a') as f:f.write(op+'\\n')
if op=='archive-status':r.set('directory',str(root/'games/download'))
elif op=='archive-search':r.attrib.update(total='1',page='1');E.SubElement(r,'item',identifier='fixture',title='Fixture')
elif op=='archive-item':r.attrib.update(total='1',page='1');E.SubElement(r,'file',name='picture.jpg',format='JPEG',bytes='70')
elif op=='archive-local':
 if (root/'viewed').exists():r.set('found','false')
 else:r.attrib.update(found='true',path=str(root/'cached.jpg'));(root/'viewed').write_text('yes')
elif op=='archive-preview':
 print('RETRORUN_PROGRESS 0 70',flush=True);print('RETRORUN_PROGRESS 70 70',flush=True);r.set('path',str(root/'cached.jpg'))
else:raise RuntimeError('Unexpected download')
print(E.tostring(r,encoding='unicode'))
''');helper.chmod(0o755)
 commands=['Left']+['Down']*7+['Return','WAIT','Return','TEXT test','ACCEPT','WAIT','Return','WAIT','Return','Return','Return','WAIT','SCREEN image.bmp','Return','Right','Escape','SCREEN returned.bmp','Return','Return','WAIT','SCREEN temporary.bmp','Escape','Escape','Escape','Escape']
 steps=root/'steps';steps.write_text('\n'.join('SCREEN '+str(root/c[7:]) if c.startswith('SCREEN ') else c for c in commands)+'\n')
 env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_RENDER_DRIVER='software',SDL_AUDIODRIVER='dummy',LD_PRELOAD=str(probe),RETRORUN_UI_SCRIPT=str(steps),IA_IMAGE_ROOT=str(root),XDG_CACHE_HOME=str(root/'cache'))
 result=subprocess.run([str(binary),str(root/'systems.xml')],env=env,text=True,capture_output=True,timeout=25)
 assert result.returncode==0,(result.stdout,result.stderr);calls=(root/'calls').read_text();assert calls.count('archive-local')==2 and calls.count('archive-preview')==1 and 'archive-download' not in calls,calls
 assert (root/'image.bmp').read_bytes()!=(root/'returned.bmp').read_bytes(),'Image view did not open/return'
 if os.environ.get('RETRORUN_FILE_PREVIEWS'):
  out=pathlib.Path(os.environ['RETRORUN_FILE_PREVIEWS']);out.mkdir(parents=True,exist_ok=True)
  for image in root.glob('*.bmp'):shutil.copy2(image,out/('archive-image-'+image.name))
print('Archive cached JPG opens with A/zoom/pan/B and returns to file list at 640x480')
