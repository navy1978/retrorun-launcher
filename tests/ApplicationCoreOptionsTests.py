"""Real UI: active-renderer groups and scroll/selection restoration after Back."""
import os,sys,tempfile,pathlib,shutil,subprocess,xml.etree.ElementTree as ET
launcher,probe,manager=map(pathlib.Path,sys.argv[1:])
with tempfile.TemporaryDirectory(prefix='rr-core-groups-') as temporary:
 root=pathlib.Path(temporary);binary=root/'retrorun-launcher';shutil.copy2(launcher,binary);shutil.copy2(manager,root/'retrorun-core-manager');(root/'resources').symlink_to(launcher.parent/'resources',target_is_directory=True)
 (root/'roms').mkdir();rom=root/'roms/Fixture.z64';rom.write_bytes(b'fixture');core=root/'fixture.so';core.write_bytes(b'not an emulator');catalogs=root/'catalogs';catalogs.mkdir()
 options=ET.Element('coreOptions',core=core.name,bytes=str(core.stat().st_size),modified=str(core.stat().st_mtime_ns))
 def option(key,label,default,values):
  o=ET.SubElement(options,'option',key=key,label=label,default=default,description='Spiegazione opzione: modalità video e qualità. UTF-8, nessuna modifica automatica.')
  for value in values:ET.SubElement(o,'value',id=value,label=value)
 option('parallel-n64-gfxplugin','GFX Plugin','rice',['rice','glide64'])
 option('parallel-n64-cpucore','CPU Core','dynamic_recompiler',['dynamic_recompiler','cached_interpreter'])
 option('parallel-n64-glide64-test','Wrong renderer','enabled',['enabled','disabled'])
 option('parallel-n64-filtering','(Glide64) Texture Filtering','nearest',['nearest','linear'])
 option('parallel-n64-gfxplugin-accuracy','GFX Accuracy','medium',['medium','high'])
 for i in range(12):option('parallel-n64-rice-test'+str(i),'Rice option '+str(i),'enabled',['enabled','disabled'])
 ET.ElementTree(options).write(catalogs/(core.name+'.xml'))
 (root/'runtime.cfg').write_text('retrorun_pixel_perfect = false\n')
 (root/'systems.xml').write_text(f'<systemList><system><name>n64</name><path>{root}/roms</path><extension>.z64</extension><retrorun><executable>/bin/true</executable><core>{core}</core><coreOptions>{catalogs}</coreOptions><config>{root}/runtime.cfg</config></retrorun></system></systemList>')
 (root/'launcher.xml').write_text('<launcher><sleepMinutes>0</sleepMinutes><uiSounds>false</uiSounds><uiAnimations>false</uiAnimations><systemAnimations>false</systemAnimations></launcher>')
 commands=['Return','f',*['Down']*4,'Return','Down','Return','Down','Down','Return',*['Down']*10,'SCREEN before.bmp','Return','Escape','SCREEN after.bmp','Return','Down','Down','Return','Escape',*['WAIT']*14,'Return','SCREEN choice.bmp','Escape','Escape','SCREEN groups.bmp','Up','Up','Return','Down','Down','Return','Escape','Down','Down','Return','Return','Down','Down','Return','Escape','Escape','Up','Return','Down','Return','Down','Down','Return']
 script=root/'steps';script.write_text('\n'.join('SCREEN '+str(root/c[7:]) if c.startswith('SCREEN ') else c for c in commands)+'\n')
 env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_RENDER_DRIVER='software',SDL_AUDIODRIVER='dummy',LD_PRELOAD=str(probe),RETRORUN_UI_SCRIPT=str(script),XDG_CACHE_HOME=str(root/'cache'))
 result=subprocess.run([str(binary),str(root/'systems.xml')],env=env,capture_output=True,text=True,timeout=30)
 assert result.returncode==0,(result.stdout,result.stderr)
 assert (root/'before.bmp').read_bytes()==(root/'after.bmp').read_bytes(),'Selection/scroll changed on Back'
 saved=ET.parse(root/'retrorun-profiles.xml').getroot().find('game');setting=saved.find('setting')
 assert setting.get('key')=='parallel-n64-rice-test10' and setting.get('value')=='disabled',ET.tostring(saved)
 values={s.get('key'):s.get('value') for s in saved.findall('setting')}
 assert values.get('parallel-n64-gfxplugin')=='glide64' and values.get('parallel-n64-glide64-test')=='disabled',values
 assert values.get('parallel-n64-cpucore')=='cached_interpreter',values
 if os.environ.get('RETRORUN_CORE_PREVIEWS'):
  out=pathlib.Path(os.environ['RETRORUN_CORE_PREVIEWS']);out.mkdir(parents=True,exist_ok=True)
  for image in root.glob('*.bmp'):shutil.copy2(image,out/image.name)
 # Non-N64 cores use advertised categories or conservative legacy classification.
 for key,label,category in [('fixture-quality','Quality','Picture'),('fixture-audio','Audio latency',None)]:
  options.clear();options.attrib.update(core=core.name,bytes=str(core.stat().st_size),modified=str(core.stat().st_mtime_ns))
  option(key,label,'accurate',['fast','accurate'])
  if category:options.find('option').set('category',category)
  ET.ElementTree(options).write(catalogs/(core.name+'.xml'))
  (root/'retrorun-profiles.xml').unlink()
  commands=['Return','f',*['Down']*4,'Return','Down','Return','Return','Return','Down','Return']
  script.write_text('\n'.join(commands)+'\n')
  result=subprocess.run([str(binary),str(root/'systems.xml')],env=env,capture_output=True,text=True,timeout=30)
  assert result.returncode==0,(result.stdout,result.stderr)
  saved=ET.parse(root/'retrorun-profiles.xml').getroot().find('game')
  assert saved.find('setting').get('key')==key and saved.find('setting').get('value')=='fast',ET.tostring(saved)
print('Active renderer grouped, unrelated options hidden, selection/scroll restored and choice persisted')
