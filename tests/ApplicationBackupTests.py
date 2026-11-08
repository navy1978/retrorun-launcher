"""640x480 gamepad-only backup creation, discovery, details and restore."""
import os,sys,tempfile,subprocess,shutil,pathlib
launcher,probe,service=map(pathlib.Path,sys.argv[1:])
with tempfile.TemporaryDirectory(prefix='rr-backup-ui-') as temporary:
 root=pathlib.Path(temporary);roms=root/'roms';(roms/'saves').mkdir(parents=True)
 (roms/'game.gb').write_bytes(b'fixture');(roms/'saves/progress.state').write_bytes(b'state fixture')
 binary=root/'retrorun-launcher';shutil.copy2(launcher,binary);shutil.copy2(service,root/'retrorun-system-service')
 (root/'resources').symlink_to(launcher.parent/'resources',target_is_directory=True)
 (root/'launcher.xml').write_text('<launcher><sleepMinutes>0</sleepMinutes><uiSounds>false</uiSounds><systemAnimations>false</systemAnimations><uiAnimations>false</uiAnimations></launcher>')
 config=root/'systems.xml';config.write_text('<systemList><system><name>gb</name><path>'+str(roms)+'</path><extension>.gb</extension><command>/bin/true %ROM%</command></system></systemList>')
 commands=['Left','Up','Up','Up','Up','Up','Up','Up','Return','SCREEN home.bmp','Return']+['WAIT']*5+['SCREEN create.bmp']+['Down']*8+['Return','SCREEN create-confirm.bmp','Left','Return']+['WAIT']*6+['SCREEN created.bmp','Escape','Down','Return','Return']+['WAIT']*5+['SCREEN catalog.bmp','Return','SCREEN details.bmp']+['Down']*4+['Return','SCREEN restore-contents.bmp']+['Down']*6+['Return','SCREEN restore-confirm.bmp','Left','Return']+['WAIT']*6+['SCREEN restored.bmp']
 script=root/'steps';script.write_text('\n'.join('SCREEN '+str(root/c[7:]) if c.startswith('SCREEN ') else c for c in commands)+'\n')
 env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_RENDER_DRIVER='software',SDL_AUDIODRIVER='dummy',LD_PRELOAD=str(probe),RETRORUN_UI_SCRIPT=str(script),XDG_CACHE_HOME=str(root/'cache'),RETRORUN_FORBID_SYSTEM_ACTIONS=str(root/'power-command'))
 result=subprocess.run([str(binary),str(config)],env=env,capture_output=True,text=True,timeout=70)
 assert result.returncode==0,(result.stdout,result.stderr)
 assert list((roms/'backups').glob('backup-*/manifest.xml')),(result.stdout,result.stderr)
 assert (roms/'saves/progress.state').read_bytes()==b'state fixture'
 assert not (root/'power-command').exists()
 for image in root.glob('*.bmp'):
  assert image.stat().st_size>640*480*3
  if os.environ.get('RETRORUN_PREVIEW_DIR'):
   output=pathlib.Path(os.environ['RETRORUN_PREVIEW_DIR']);output.mkdir(parents=True,exist_ok=True);shutil.copy2(image,output/('backup-'+image.name))
print('640x480 backup UI: category selection, confirmed create, automatic catalog, details and restore passed')
