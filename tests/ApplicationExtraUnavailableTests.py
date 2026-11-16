"""An unavailable initial catalog returns to X-TRA, never to another collection."""
import os,pathlib,shutil,struct,subprocess,sys,tempfile
launcher,probe=map(pathlib.Path,sys.argv[1:])
with tempfile.TemporaryDirectory(prefix='retrorun-extra-error-') as temporary:
 root=pathlib.Path(temporary);binary=root/'retrorun-launcher';shutil.copy2(launcher,binary)
 (root/'resources').symlink_to(launcher.parent/'resources',target_is_directory=True)
 (root/'roms').mkdir();(root/'launcher.xml').write_text('<launcher><sleepMinutes>0</sleepMinutes><animationLevel>off</animationLevel><uiSounds>false</uiSounds></launcher>')
 systems=root/'systems.xml';systems.write_text('<systemList><system><name>gb</name><path>'+str(root/'roms')+'</path><extension>.gb</extension><command>/bin/true %ROM%</command></system></systemList>')
 steps=['Left','Left','Down','SCREEN extra.bmp','Return','PAUSE 300','SCREEN free-error.bmp','Escape','SCREEN free-back.bmp','Down','Return','PAUSE 300','SCREEN demo-error.bmp','Escape','SCREEN demo-back.bmp']
 script=root/'steps';script.write_text('\n'.join('SCREEN '+str(root/c[7:]) if c.startswith('SCREEN ') else c for c in steps)+'\n')
 env=dict(os.environ,LD_PRELOAD=str(probe),RETRORUN_UI_SCRIPT=str(script),SDL_VIDEODRIVER='dummy',SDL_RENDER_DRIVER='software',SDL_AUDIODRIVER='dummy',XDG_CACHE_HOME=str(root/'cache'))
 result=subprocess.run([str(binary),str(systems)],env=env,capture_output=True,text=True,timeout=20)
 assert result.returncode==0,(result.stdout,result.stderr)
 def location(name):
  d=(root/name).read_bytes();offset=struct.unpack_from('<I',d,10)[0];w,h=struct.unpack_from('<ii',d,18);bits=struct.unpack_from('<H',d,28)[0];stride=((w*bits+31)//32)*4
  return b''.join(d[offset+(abs(h)-1-y if h>0 else y)*stride:offset+(abs(h)-1-y if h>0 else y)*stride+w*bits//8] for y in range(abs(h)-54,abs(h)-36))
 original=location('extra.bmp')
 assert original==location('free-back.bmp')==location('demo-back.bmp'),'Initial catalog failure Back did not restore X-TRA'
 if os.environ.get('RETRORUN_PREVIEW_DIR'):
  out=pathlib.Path(os.environ['RETRORUN_PREVIEW_DIR']);out.mkdir(parents=True,exist_ok=True)
  for file in root.glob('*.bmp'):shutil.copy2(file,out/('extra-'+file.name))
print('Unavailable Free Games/Demo Scene preserve identity and Back restores X-TRA')
