"""640x480 UI and real normal core-manager/session handoff with synthetic data."""
import hashlib,json,os,pathlib,shutil,subprocess,sys,tempfile,xml.etree.ElementTree as ET
launcher,probe,service,core,session=map(pathlib.Path,sys.argv[1:])
with tempfile.TemporaryDirectory(prefix='rr-test-suite-ui-') as tmp:
 root=pathlib.Path(tmp);games=root/'games';games.mkdir();(games/'gb').mkdir();(games/'snes').mkdir();resources=root/'resources';resources.mkdir()
 for asset in (launcher.parent/'resources').iterdir():
  if asset.name!='testsuite':(resources/asset.name).symlink_to(asset,target_is_directory=asset.is_dir())
 (resources/'testsuite').mkdir()
 for source,name in [(launcher,'retrorun-launcher'),(service,'retrorun-system-service'),(core,'retrorun-core-manager'),(session,'retrorun-launcher-session')]:shutil.copy2(source,root/name)
 rom=games/'.retrorun/test-roms/gb/fixture/fixture.gb';rom.parent.mkdir(parents=True);rom.write_bytes(b'abc')
 entry=dict(id='fixture',system='gb',name='Synthetic launch test',description='Synthetic fixture, not a game.',type='test',license='CC0-1.0',license_notice='CC0 test fixture',license_url='https://example.invalid/license',source='https://example.invalid/',download='https://example.invalid/test.gb',file='fixture.gb',archive='none',sha256=hashlib.sha256(b'abc').hexdigest(),payload_sha256=hashlib.sha256(b'abc').hexdigest(),max_bytes=1024)
 (resources/'testsuite/test-roms.json').write_text(json.dumps(dict(version=1,notice='Synthetic fixture only.',entries=[entry])))
 (root/'launcher.xml').write_text('<launcher><sleepMinutes>0</sleepMinutes><uiSounds>false</uiSounds><systemAnimations>false</systemAnimations><uiAnimations>false</uiAnimations></launcher>')
 dummy=root/'core.so';dummy.write_bytes(b'fixture');script=root/'steps';runtime=root/'fake-runtime'
 after=['WAIT']*5+['SCREEN '+str(root/'result.bmp'),'Escape']+['WAIT']*5+['SCREEN '+str(root/'list-after.bmp')]
 runtime.write_text('#!'+sys.executable+'\nimport pathlib,time,os\npathlib.Path('+repr(str(script))+').write_text('+repr('\n'.join(after)+'\n')+')\npathlib.Path('+repr(str(root/'runtime-args'))+').write_text(repr(__import__("sys").argv))\ntime.sleep(5.2)\n');runtime.chmod(0o700)
 config=root/'systems.xml';config.write_text(f'<systemList><system><name>gb</name><fullname>Game Boy</fullname><path>{games}/gb</path><extension>.gb</extension><retrorun><executable>{runtime}</executable><core>{dummy}</core><saveDirectory>{games}/saves</saveDirectory></retrorun></system><system><name>snes</name><fullname>Super Nintendo</fullname><path>{games}/snes</path></system></systemList>')
 commands=['Left','Up','Up','Up','Up','Up','Return']+['WAIT']*5+['SCREEN '+str(root/'list.bmp'),'Down','Return','SCREEN '+str(root/'details.bmp'),'Down','Down','Down','Return','SCREEN '+str(root/'confirm.bmp'),'Left','Return']+['WAIT']*50
 script.write_text('\n'.join(commands)+'\n')
 env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_RENDER_DRIVER='software',SDL_AUDIODRIVER='dummy',LD_PRELOAD=str(probe),RETRORUN_UI_SCRIPT=str(script),XDG_CACHE_HOME=str(root/'cache'),RETRORUN_FORBID_SYSTEM_ACTIONS=str(root/'forbidden'))
 run=subprocess.run([str(root/'retrorun-launcher'),str(config)],env=env,capture_output=True,text=True,timeout=65)
 if os.environ.get('RETRORUN_PREVIEW_DIR'):
  dest=pathlib.Path(os.environ['RETRORUN_PREVIEW_DIR']);dest.mkdir(parents=True,exist_ok=True)
  for image in root.glob('*.bmp'):shutil.copy2(image,dest/('testsuite-'+image.name))
 assert run.returncode==0,(run.stdout,run.stderr)
 result=root/'test-suite/results.xml';assert result.exists(),(run.stdout,run.stderr)
 record=ET.parse(result).getroot().find('test');assert record.get('status')=='TEST PASSED',(ET.tostring(record),run.stdout,run.stderr)
 assert str(dummy) in (root/'runtime-args').read_text() and str(rom) in (root/'runtime-args').read_text()
 assert not (root/'activity.xml').exists() and not (root/'forbidden').exists()
 for image in ['list.bmp','details.bmp','confirm.bmp','result.bmp','list-after.bmp']:
  p=root/image;assert p.exists() and p.stat().st_size>640*480*3,(image,run.stdout,run.stderr)
  if os.environ.get('RETRORUN_PREVIEW_DIR'):
   dest=pathlib.Path(os.environ['RETRORUN_PREVIEW_DIR']);dest.mkdir(parents=True,exist_ok=True);shutil.copy2(p,dest/('testsuite-'+image))
 print('640x480: empty library, suite list, metadata, confirmation, actual core preparation, session return and PASS; no activity pollution')
