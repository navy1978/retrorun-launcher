"""640x480 cloud UX with imported account and catalog: no technical text entry."""
import os,sys,tempfile,subprocess,shutil,pathlib
launcher,probe,service=map(pathlib.Path,sys.argv[1:])
with tempfile.TemporaryDirectory(prefix='rr-cloud-ui-') as temporary:
 root=pathlib.Path(temporary);roms=root/'roms';(roms/'saves').mkdir(parents=True);(roms/'backups').mkdir()
 (roms/'game.gb').write_bytes(b'fixture');data=root/'source';data.mkdir();(data/'progress.state').write_bytes(b'owned fixture')
 cloud=root/'cloud';cloud.mkdir()
 p=subprocess.run([str(service),'--operation','backup-export','--root',str(data),'--target-root',str(roms/'backups'),'--destination','bundle'],capture_output=True,text=True,timeout=10);assert p.returncode==0,p.stdout
 configdir=root/'home/launcher';configdir.mkdir(parents=True);rcloneconfig=configdir.parent/'rclone';rcloneconfig.mkdir()
 (rcloneconfig/'rclone.conf').write_text('[vault]\ntype = alias\nremote = '+str(cloud)+'\n');(rcloneconfig/'rclone.conf').chmod(0o600)
 fake=root/'rclone';shutil.copy2(pathlib.Path(__file__).with_name('FakeRclone.py'),fake);fake.chmod(0o700)
 binary=root/'retrorun-launcher';shutil.copy2(launcher,binary);shutil.copy2(service,root/'retrorun-system-service');(root/'resources').symlink_to(launcher.parent/'resources',target_is_directory=True)
 (configdir/'launcher.xml').write_text('<launcher><sleepMinutes>0</sleepMinutes><uiSounds>false</uiSounds><systemAnimations>false</systemAnimations><uiAnimations>false</uiAnimations></launcher>')
 systems=configdir/'systems.xml';systems.write_text('<systemList><system><name>gb</name><path>'+str(roms)+'</path><extension>.gb</extension><command>/bin/true %ROM%</command></system></systemList>')
 wait=['WAIT']*7
 commands=['Left']+['Up']*7+['Return','Down','Down','Return']+wait+['SCREEN local-catalog.bmp','Return']+['Down']*5+['Return']+wait+['SCREEN account-picker.bmp','Return','SCREEN upload-confirm.bmp','Left','Return']+wait+['SCREEN uploaded.bmp','Escape','Down','Return','Down','Return']+wait+['Return']+wait+['SCREEN cloud-catalog.bmp','Return']+['Down']*4+['Return','SCREEN cloud-restore-confirm.bmp','Left','Return']+wait+['SCREEN restored.bmp']
 script=root/'steps';script.write_text('\n'.join('SCREEN '+str(root/c[7:]) if c.startswith('SCREEN ') else c for c in commands)+'\n')
 env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_RENDER_DRIVER='software',SDL_AUDIODRIVER='dummy',LD_PRELOAD=str(probe),RETRORUN_UI_SCRIPT=str(script),XDG_CACHE_HOME=str(root/'cache'),RETRORUN_RCLONE_EXECUTABLE=str(fake),RR_ARGV_LOG=str(root/'rclone-argv.log'),RETRORUN_FORBID_SYSTEM_ACTIONS=str(root/'power-command'))
 result=subprocess.run([str(binary),str(systems)],env=env,capture_output=True,text=True,timeout=100)
 for image in root.glob('*.bmp'):
  if os.environ.get('RETRORUN_PREVIEW_DIR'):
   output=pathlib.Path(os.environ['RETRORUN_PREVIEW_DIR']);output.mkdir(parents=True,exist_ok=True);shutil.copy2(image,output/('cloud-'+image.name))
 assert result.returncode==0,(result.stdout,result.stderr)
 assert list(cloud.rglob('manifest.xml')),(result.stdout,result.stderr)
 recovered=list((roms/'restored').glob('recovered-*/progress.state'));assert recovered and recovered[0].read_bytes()==b'owned fixture',(result.stdout,result.stderr)
 assert not (root/'power-command').exists()
print('640x480 cloud UI: automatic local/cloud catalogs, friendly account picker, confirmed upload and backward-compatible recovery passed')
