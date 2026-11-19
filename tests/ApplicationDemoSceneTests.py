"""Real SDL UI, worker and supervisor; original fixtures, no demo binaries."""
import os,sys,pathlib,tempfile,subprocess,shutil,json,struct,zlib,xml.etree.ElementTree as ET
launcher,worker,probe=map(lambda p:pathlib.Path(p).resolve(),sys.argv[1:4])
with tempfile.TemporaryDirectory(prefix='rr-demoscene-ui-') as tmp:
 root=pathlib.Path(tmp).resolve();demos=root/'DOS Demos';folder=demos/'Second Reality';folder.mkdir(parents=True);exe=folder/'SECOND.EXE';exe.write_bytes(b'Original fixture data, never executed as Linux code');(folder/'REALITY.FC').write_bytes(b'Original fixture support data')
 def chunk(k,d):return struct.pack('>I',len(d))+k+d+struct.pack('>I',zlib.crc32(k+d)&0xffffffff)
 (folder/'cover.png').write_bytes(b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>IIBBBBB',8,8,8,6,0,0,0))+chunk(b'IDAT',zlib.compress((b'\0'+bytes([20,130,170,255])*8)*8))+chunk(b'IEND',b''))
 (folder/'demo.xml').write_text('<demo><executable>SECOND.EXE</executable><cycles>26800</cycles><options><option key="dosbox_pure_sblaster_type" value="sbpro2"/></options></demo>')
 (folder/'metadata.xml').write_text('<gameList><game><path>SECOND.EXE</path><name>Second Reality fixture</name><developer>Fixture Crew</developer><releasedate>19930801000000</releasedate><desc>Original test fixture metadata.</desc></game></gameList>')
 config=root/'global.cfg';config.write_text('retrorun_pixel_perfect = true\n');original=config.read_bytes();cores=root/'core directory';cores.mkdir();(cores/'dosbox_pure_libretro.so').write_bytes(b'Original nonexecuted core fixture')
 captured=root/'launched.json';fake=root/'fake-frontend';fake.write_text('#!/usr/bin/python3\nimport os,sys,json,pathlib\npathlib.Path('+repr(str(captured))+').write_text(json.dumps(sys.argv[1:]))\npathlib.Path(os.environ["RETRORUN_UI_SCRIPT"]).write_text('+repr('PAUSE 500\nSCREEN '+str(root/'resumed.bmp')+'\nEscape\nSCREEN '+str(root/'tools-return.bmp')+'\nReturn\nPAUSE 400\nSCREEN '+str(root/'reopened.bmp')+'\n')+')\n');fake.chmod(0o700)
 settings=root/'launcher.xml';settings.write_text('<launcher><demoScenePath>'+str(demos)+'</demoScenePath><animationLevel>off</animationLevel><uiSounds>false</uiSounds><sleepMinutes>0</sleepMinutes></launcher>')
 systems=root/'systems.xml';systems.write_text('<systemList><system><name>dos</name><fullname>DOS</fullname><path>'+str(root/'roms/dos')+'</path><extension>.com .exe</extension><retrorun><executable>'+str(fake)+'</executable><core>other.so</core><config>'+str(config)+'</config><userCores>'+str(cores)+'</userCores><systemCores>'+str(root/'no-system-cores')+'</systemCores></retrorun></system></systemList>')
 binary=root/'retrorun-launcher';shutil.copy2(launcher,binary);shutil.copy2(worker,root/'retrorun-library-service');shutil.copy2(launcher.parent/'retrorun-launcher-session',root/'retrorun-launcher-session');resources=root/'resources';resources.mkdir()
 for item in (launcher.parent/'resources').iterdir():
  if item.name!='demoscene':(resources/item.name).symlink_to(item,target_is_directory=item.is_dir())
 (resources/'demoscene').mkdir();(resources/'demoscene/catalog.json').write_text('{"schema_version":1,"catalog_version":"original-empty-fixture","games":[]}')
 shutil.copy2(launcher.parent/'retrorun-system-service',root/'retrorun-system-service')
 steps=root/'steps';steps.write_text('Left\nLeft\nUp\nUp\nSCREEN '+str(root/'tool.bmp')+'\nReturn\nPAUSE 600\nSCREEN '+str(root/'list.bmp')+'\nf\nReturn\nEscape\nf\nDown\nReturn\nSCREEN '+str(root/'info.bmp')+'\nEscape\nReturn\n')
 env=dict(os.environ,LD_PRELOAD=str(probe),RETRORUN_UI_SCRIPT=str(steps),RETRORUN_UI_BEFORE_PRESENT=str(root/'live.bmp'),SDL_VIDEODRIVER='dummy',SDL_RENDER_DRIVER='software',SDL_AUDIODRIVER='dummy',XDG_CACHE_HOME=str(root/'cache'))
 result=subprocess.run([str(binary),str(systems)],env=env,capture_output=True,text=True,timeout=35);assert result.returncode==0,(result.stdout,result.stderr)
 assert captured.exists(),(result.stdout,result.stderr)
 args=json.loads(captured.read_text());assert args[-1]==str(exe) and args[-2]==str(cores/'dosbox_pure_libretro.so'),args
 runtime=pathlib.Path(args[args.index('-c')+1]);assert 'dosbox_pure_cycles = 26800' in runtime.read_text();assert config.read_bytes()==original
 assert (root/'resumed.bmp').exists() and (root/'tools-return.bmp').exists() and (root/'reopened.bmp').exists(),'Supervisor did not restore Demo Scene'
 assert 'section=demoscene' in result.stdout and 'visible_systems=0' in result.stdout,'Demo Scene leaked into normal systems'
 favorites=ET.parse(root/'favorites.xml').getroot();assert any(n.attrib.get('system')=='demoscene' for n in favorites.iter()),ET.tostring(favorites)
 activity=ET.parse(root/'activity.xml').getroot();assert any(n.attrib.get('system')=='demoscene' for n in activity.iter()),ET.tostring(activity)
 # Fresh sessions exercise empty and missing-core notifications through the real UI.
 def fresh(commands,name):
  steps.write_text('\n'.join(commands)+'\n')
  run=subprocess.run([str(binary),str(systems),'--state',str(root/(name+'.state'))],env=env,capture_output=True,text=True,timeout=20)
  assert run.returncode==0,(run.stdout,run.stderr)
  return run
 (cores/'dosbox_pure_libretro.so').unlink()
 missing=fresh(['Left','Left','Up','Up','Return','PAUSE 400','Return','PAUSE 300','SCREEN '+str(root/'missing-core.bmp'),'Escape','Escape'],'missing')
 assert 'DOSBox Pure core not found.' in missing.stderr,missing.stderr
 empty=root/'empty';empty.mkdir();settings.write_text('<launcher><demoScenePath>'+str(empty)+'</demoScenePath></launcher>')
 fresh(['Left','Left','Up','Up','Return','PAUSE 400','SCREEN '+str(root/'empty.bmp'),'Escape'],'empty')
 assert (root/'empty.bmp').exists() and (root/'missing-core.bmp').exists()
 if os.environ.get('RETRORUN_DEMOSCENE_PREVIEWS'):
  out=pathlib.Path(os.environ['RETRORUN_DEMOSCENE_PREVIEWS']);out.mkdir(parents=True,exist_ok=True)
  for file in root.glob('*.bmp'):shutil.copy2(file,out/file.name)
  (out/'ui.log').write_text(result.stdout+'\n'+result.stderr)
print('Demo Scene Tools navigation, metadata/artwork, favorite, configured launch and supervisor return passed')
