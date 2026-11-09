"""Actual SDL navigation: resolved game override, cancel, bypass and fallback."""
import os,sys,tempfile,pathlib,subprocess,shutil,json,xml.etree.ElementTree as E
launcher,probe,manager=map(pathlib.Path,sys.argv[1:])
for status,confirm,slow,expected in [('issue',False,False,False),('issue',True,False,True),('ok',False,False,True),('unavailable',False,False,True),('ok',False,True,False),('absent',False,False,True)]:
 with tempfile.TemporaryDirectory(prefix='rr-check-ui-') as temporary:
  root=pathlib.Path(temporary);binary=root/'retrorun-launcher';shutil.copy2(launcher,binary);shutil.copy2(manager,root/'retrorun-core-manager');(root/'resources').symlink_to(launcher.parent/'resources',target_is_directory=True)
  (root/'roms').mkdir();rom=root/'roms/fixture.zip';rom.write_bytes(b'synthetic fixture');(root/'cores').mkdir()
  for core in ['fbneo_libretro.so','mame2003_plus_libretro.so']:(root/'cores'/core).write_bytes(b'fixture')
  (root/'runtime.cfg').write_text('retrorun_pixel_perfect = false\n')
  (root/'systems.xml').write_text(f'<systemList><system><name>arcade</name><path>{root}/roms</path><extension>.zip</extension><retrorun><executable>/bin/true</executable><core>fbneo_libretro.so</core><cores><core>mame2003_plus_libretro.so</core></cores><systemCores>{root}/cores</systemCores><userCores>{root}/user</userCores><config>{root}/runtime.cfg</config><systemDirectory>{root}/bios</systemDirectory></retrorun></system></systemList>')
  # Override is deliberately different from the directory's default core.
  prefs=E.Element('retroRunProfiles',version='1');E.SubElement(prefs,'game',system='arcade',rom=str(rom),core='mame2003_plus_libretro.so',source='system');E.ElementTree(prefs).write(root/'retrorun-profiles.xml')
  (root/'launcher.xml').write_text('<launcher><sleepMinutes>0</sleepMinutes><uiSounds>false</uiSounds><uiAnimations>false</uiAnimations><systemAnimations>false</systemAnimations></launcher>')
  # Executed only in a test fixture, never installed on a device.
  supervisor=root/'retrorun-launcher-session';supervisor.write_text('#!/usr/bin/python3\nimport sys,json\nfrom pathlib import Path\nPath('+repr(str(root/'handoff.json'))+').write_text(json.dumps(sys.argv[1:]))\n');supervisor.chmod(0o755)
  worker=root/'retrorun-arcade-check';worker.write_text('#!/usr/bin/python3\nimport sys,json,time\nfrom pathlib import Path\nPath('+repr(str(root/'request.json'))+').write_text(json.dumps(sys.argv[1:]))\ntime.sleep('+('5' if slow else '0')+')\nprint('+repr(f'<arcadeCheck status="{status}" kind="bios"><message>Synthetic missing BIOS fixture</message></arcadeCheck>')+')\n');worker.chmod(0o755)
  if status=='absent':worker.unlink()
  commands=['Return','Return','WAIT']
  if slow:commands+=['Escape','WAIT']
  else:
   commands+=['WAIT']*3
   if status=='issue':commands+=(['Left','Return'] if confirm else ['Return'])
  commands+=['WAIT']*3
  steps=root/'steps';steps.write_text('\n'.join(commands)+'\n')
  env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_RENDER_DRIVER='software',SDL_AUDIODRIVER='dummy',LD_PRELOAD=str(probe),RETRORUN_UI_SCRIPT=str(steps),XDG_CACHE_HOME=str(root/'cache'))
  result=subprocess.run([str(binary),str(root/'systems.xml')],env=env,capture_output=True,text=True,timeout=20)
  assert result.returncode==0,(status,slow,result.stdout,result.stderr)
  if status!='absent':
   assert (root/'request.json').exists(),(result.stdout,result.stderr)
   args=json.loads((root/'request.json').read_text());assert args[args.index('--core')+1].endswith('mame2003_plus_libretro.so'),args
   assert args[args.index('--bios')+1]==str(root/'bios'),args
  assert (root/'handoff.json').exists()==expected,(status,confirm,slow,result.stdout,result.stderr)
  if expected:assert any(arg.endswith('/mame2003_plus_libretro.so') for arg in json.loads((root/'handoff.json').read_text()))
print('Pre-launch check uses game override; cancel, Launch Anyway, valid and unavailable handoffs passed')
