"""Actual game-context input submenu, persisted choice, and Back navigation."""
import os,sys,tempfile,pathlib,shutil,subprocess,xml.etree.ElementTree as ET
launcher,probe,manager=map(pathlib.Path,sys.argv[1:])
with tempfile.TemporaryDirectory(prefix='rr-input-submenu-') as temporary:
 root=pathlib.Path(temporary);binary=root/'retrorun-launcher';shutil.copy2(launcher,binary);shutil.copy2(manager,root/'retrorun-core-manager');(root/'resources').symlink_to(launcher.parent/'resources',target_is_directory=True)
 (root/'roms').mkdir();rom=root/'roms/Fixture.gb';rom.write_bytes(b'synthetic fixture');core=root/'fixture.so';core.write_bytes(b'not an emulator')
 (root/'runtime.cfg').write_text('retrorun_pixel_perfect = false\n')
 (root/'systems.xml').write_text(f'<systemList><system><name>gb</name><path>{root}/roms</path><extension>.gb</extension><retrorun><executable>/bin/true</executable><core>{core}</core><config>{root}/runtime.cfg</config></retrorun></system></systemList>')
 (root/'launcher.xml').write_text('<launcher><sleepMinutes>0</sleepMinutes><uiSounds>false</uiSounds><uiAnimations>false</uiAnimations><systemAnimations>false</systemAnimations></launcher>')
 commands=['Return','f',*['Down']*4,'Return','SCREEN advanced.bmp','Down','Down','Return','SCREEN buttons.bmp','Return','Down','Return','Escape','SCREEN selected.bmp','Escape','Escape']
 script=root/'steps';script.write_text('\n'.join('SCREEN '+str(root/c[7:]) if c.startswith('SCREEN ') else c for c in commands)+'\n')
 env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_RENDER_DRIVER='software',SDL_AUDIODRIVER='dummy',LD_PRELOAD=str(probe),RETRORUN_UI_SCRIPT=str(script),XDG_CACHE_HOME=str(root/'cache'))
 result=subprocess.run([str(binary),str(root/'systems.xml')],env=env,capture_output=True,text=True,timeout=20)
 assert result.returncode==0,(result.stdout,result.stderr)
 if os.environ.get('RETRORUN_INPUT_PREVIEWS'):
  out=pathlib.Path(os.environ['RETRORUN_INPUT_PREVIEWS']);out.mkdir(parents=True,exist_ok=True)
  for image in root.glob('*.bmp'):shutil.copy2(image,out/image.name)
 assert (root/'retrorun-profiles.xml').exists(),(result.stdout,result.stderr)
 saved=ET.parse(root/'retrorun-profiles.xml').getroot().find('game');setting=saved.find('setting')
 assert saved.get('rom')==str(rom) and setting.get('key')=='retrorun_mapping_button_up' and setting.get('value')=='DPadUp',ET.tostring(saved)
 assert (root/'advanced.bmp').read_bytes()!=(root/'buttons.bmp').read_bytes()
print('Game advanced options: dedicated button submenu, saved game mapping and Back passed')
