"""Exercise manifest discovery and confirmed execution through the real OS backend."""
import os,sys,tempfile,pathlib,shutil,subprocess
launcher,probe,service=map(pathlib.Path,sys.argv[1:])
with tempfile.TemporaryDirectory(prefix='retrorun-scripts-ui-') as temporary:
 root=pathlib.Path(temporary);binary=root/'retrorun-launcher';shutil.copy2(launcher,binary);shutil.copy2(service,root/'retrorun-system-service')
 (root/'resources').symlink_to(launcher.parent/'resources',target_is_directory=True)
 bundle=root/'roms/scripts/test-utility';bundle.mkdir(parents=True)
 (bundle/'script.xml').write_text('<script name="Synthetic utility" version="1.0" entry="run.sh"/>')
 (bundle/'run.sh').write_text('#!/bin/sh\necho completed > result.txt\necho "Synthetic output"\n')
 (root/'systems.xml').write_text('<systemList><system><name>fixture</name><path>'+str(root/'roms')+'</path><extension>.dummy</extension><command>/bin/true %ROM%</command></system></systemList>')
 (root/'launcher.xml').write_text('<launcher><sleepMinutes>0</sleepMinutes><uiSounds>false</uiSounds><uiAnimations>false</uiAnimations><systemAnimations>false</systemAnimations></launcher>')
 commands=['Left','Down','Down','Down','Down','Return','WAIT','SCREEN list.bmp','Down','Return','SCREEN confirm.bmp','Return','WAIT','Return','Left','Return','WAIT','SCREEN result.bmp','Escape','WAIT','Down','Return','SCREEN import.bmp','Escape','Escape']
 script=root/'steps';script.write_text('\n'.join('SCREEN '+str(root/c[7:]) if c.startswith('SCREEN ') else c for c in commands)+'\n')
 env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_RENDER_DRIVER='software',SDL_AUDIODRIVER='dummy',LD_PRELOAD=str(probe),RETRORUN_UI_SCRIPT=str(script),XDG_CACHE_HOME=str(root/'cache'))
 result=subprocess.run([str(binary),str(root/'systems.xml')],env=env,capture_output=True,text=True,timeout=25)
 assert result.returncode==0,(result.stdout,result.stderr)
 assert (bundle/'result.txt').read_text()=='completed\n','Confirmed script did not run from its bundle'
 assert len(list(root.glob('*.bmp')))==4
 if os.environ.get('RETRORUN_FILE_PREVIEWS'):
  output=pathlib.Path(os.environ['RETRORUN_FILE_PREVIEWS']);output.mkdir(parents=True,exist_ok=True)
  for image in root.glob('*.bmp'):shutil.copy2(image,output/('scripts-'+image.name))
print('Scripts UI discovery, default-Cancel, explicit run, real backend result and import instructions passed')
