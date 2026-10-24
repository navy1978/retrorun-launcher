import os,sys,tempfile,pathlib,shutil,subprocess
launcher,probe,service=map(pathlib.Path,sys.argv[1:])
with tempfile.TemporaryDirectory(prefix='retrorun-tranche-settings-') as temporary:
    root=pathlib.Path(temporary);binary=root/'retrorun-launcher';shutil.copy2(launcher,binary);shutil.copy2(service,root/'retrorun-system-service');(root/'resources').symlink_to(launcher.parent/'resources',target_is_directory=True)
    for name in ('roms','stable','user'):(root/name).mkdir()
    config=root/'systems.xml';config.write_text('<systemList><system><name>gb</name><path>'+str(root/'roms')+'</path><extension>.gb</extension><retrorun><executable>/bin/true</executable><core>fixture_libretro.so</core><systemCores>'+str(root/'stable')+'</systemCores><userCores>'+str(root/'user')+'</userCores><config>'+str(root/'runtime.cfg')+'</config></retrorun></system></systemList>')
    original='# Preserved global configuration\nretrorun_audio_buffer = 512\n';(root/'runtime.cfg').write_text(original)
    (root/'launcher.xml').write_text('<launcher><sleepMinutes>0</sleepMinutes><uiSounds>false</uiSounds><systemAnimations>false</systemAnimations><uiAnimations>false</uiAnimations></launcher>')
    commands=['Left','Return','Up','Up','Return','SCREEN cores.bmp','Escape','Up','Return','SCREEN controls.bmp','Return','Down','Return','SCREEN applied.bmp','Return','Up','Return','Escape']+['Up']*4+['Return','Up','Return','SCREEN clock.bmp','Escape','Escape']
    script=root/'steps.txt';script.write_text('\n'.join('SCREEN '+str(root/c[7:]) if c.startswith('SCREEN ') else c for c in commands)+'\n')
    env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_RENDER_DRIVER='software',SDL_AUDIODRIVER='dummy',LD_PRELOAD=str(probe),RETRORUN_UI_SCRIPT=str(script),XDG_CACHE_HOME=str(root/'cache'))
    result=subprocess.run([str(binary),str(config)],env=env,capture_output=True,text=True,timeout=20)
    assert result.returncode==0,(result.stdout,result.stderr)
    assert (root/'runtime.cfg').read_text()==original,'Reset to Auto did not preserve global configuration'
    assert len(list(root.glob('*.bmp')))==4
    if os.environ.get('RETRORUN_FILE_PREVIEWS'):
        output=pathlib.Path(os.environ['RETRORUN_FILE_PREVIEWS']);output.mkdir(parents=True,exist_ok=True)
        for image in root.glob('*.bmp'):shutil.copy2(image,output/image.name)
print('640x480 Settings: core manager, persisted mapping/Auto, modal Back and platform-gated clock passed')
