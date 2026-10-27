"""Real 640x480/controller UI against a deterministic on-demand Archive service."""
import os,sys,tempfile,pathlib,shutil,subprocess,json,xml.etree.ElementTree as ET
launcher,probe=map(pathlib.Path,sys.argv[1:])
with tempfile.TemporaryDirectory(prefix='retrorun-archive-ui-') as temporary:
 root=pathlib.Path(temporary);binary=root/'retrorun-launcher';shutil.copy2(launcher,binary)
 (root/'resources').symlink_to(launcher.parent/'resources',target_is_directory=True);(root/'roms').mkdir()
 (root/'systems.xml').write_text('<systemList><system><name>fixture</name><path>'+str(root/'roms')+'</path><extension>.dummy</extension><command>/bin/true %ROM%</command></system></systemList>')
 (root/'launcher.xml').write_text('<launcher><sleepMinutes>0</sleepMinutes><uiSounds>false</uiSounds><uiAnimations>false</uiAnimations><systemAnimations>false</systemAnimations></launcher>')
 helper=root/'retrorun-system-service'
 helper.write_text('''#!/usr/bin/python3
from pathlib import Path
import sys,os,json,time,xml.etree.ElementTree as ET
root=Path(os.environ['ARCHIVE_UI_ROOT']);args=dict(zip(sys.argv[1::2],sys.argv[2::2]));op=args['--operation']
with (root/'calls').open('a') as f:f.write(json.dumps(args)+'\\n')
r=ET.Element('systemResult')
if op=='archive-status':r.set('directory',str(root/'downloads'))
elif op=='archive-search':
 if args['--page']=='2':time.sleep(0.9)
 r.set('total','51');r.set('page',args['--page']);ET.SubElement(r,'item',identifier='fixture-item',title='Example result '+('W'*1200),creator='Example author',date='2026',mediatype='texts')
elif op=='archive-item':
 r.attrib.update(identifier='fixture-item',title='Example result '+('W'*1200),creator='Example author',description='Description from external metadata',total='1',page='1')
 ET.SubElement(r,'file',name='folder/notes & example.txt',bytes='1024',format='Text')
elif op=='archive-download':
 assert ET.parse(args['--preferences']).getroot().findtext('archiveNoticeVersion')=='1'
 print('RETRORUN_PROGRESS 0 1024',flush=True);print('RETRORUN_PROGRESS 1024 1024',flush=True)
 r.set('path',str(root/'downloads/fixture-item/folder/notes & example.txt'));(root/'completed').write_text('explicit download')
else:raise RuntimeError(op)
print(ET.tostring(r,encoding='unicode'))
''');helper.chmod(0o755)
 commands=['Left']+['Down']*2+['Return','WAIT','SCREEN home.bmp','Return','TEXT arbitrary + words','ACCEPT','WAIT','SCREEN results.bmp','PageDown','Escape','PageDown','WAIT','WAIT','WAIT','WAIT','PageUp','WAIT','Return','WAIT','SCREEN item.bmp','Down','Return','SCREEN title.bmp','Escape','Up','Return','SCREEN files.bmp','Return','SCREEN file.bmp','Down','Return','SCREEN filename.bmp','Escape','Up','Return','SCREEN notice.bmp','Return','Return','Left','Return','SCREEN confirm.bmp','Return','Return','Left','Return','WAIT','SCREEN completed.bmp','Escape','Escape','Escape','Escape']
 script=root/'steps';script.write_text('\n'.join('SCREEN '+str(root/c[7:]) if c.startswith('SCREEN ') else c for c in commands)+'\n')
 env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_RENDER_DRIVER='software',SDL_AUDIODRIVER='dummy',LD_PRELOAD=str(probe),RETRORUN_UI_SCRIPT=str(script),ARCHIVE_UI_ROOT=str(root),XDG_CACHE_HOME=str(root/'cache'))
 result=subprocess.run([str(binary),str(root/'systems.xml')],env=env,capture_output=True,text=True,timeout=35)
 assert result.returncode==0,(result.stdout,result.stderr)
 calls=[json.loads(line) for line in (root/'calls').read_text().splitlines()]
 search=[call for call in calls if call['--operation']=='archive-search']
 assert [call['--page'] for call in search]==['1','2','2','1'],calls
 assert all(call['--query']=='arbitrary + words' for call in search),calls
 assert len([call for call in calls if call['--operation']=='archive-download'])==1,calls
 assert (root/'completed').read_text()=='explicit download'
 settings=ET.parse(root/'launcher.xml').getroot();assert settings.findtext('archiveNoticeVersion')=='1' and settings.findtext('uiSounds')=='false'
 assert len(list(root.glob('*.bmp')))==10
 if os.environ.get('RETRORUN_FILE_PREVIEWS'):
  output=pathlib.Path(os.environ['RETRORUN_FILE_PREVIEWS']);output.mkdir(parents=True,exist_ok=True)
  for image in root.glob('*.bmp'):shutil.copy2(image,output/('archive-'+image.name))
print('Archive controller search/paging/item/files, notice/confirmation cancellation, persisted acknowledgement and explicit download passed')
