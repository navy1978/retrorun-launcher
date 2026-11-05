import os,sys,tempfile,subprocess,shutil,pathlib,struct,zlib
launcher,probe,service=map(pathlib.Path,sys.argv[1:])
artifact=os.environ.get('RETRORUN_FILE_PREVIEWS')
with tempfile.TemporaryDirectory(prefix='retrorun-file-ui-') as temporary:
    root=pathlib.Path(temporary);roms=root/'roms';roms.mkdir();destination=roms/'destination';destination.mkdir()
    (roms/'01.txt').write_text('A file viewer uses the full screen.\n'+'Long line '+'readable text '*25+'\n'+''.join('Line '+str(i)+'\n' for i in range(80)))
    def chunk(kind,content):return struct.pack('>I',len(content))+kind+content+struct.pack('>I',zlib.crc32(kind+content)&0xffffffff)
    width,height=160,120;pixels=b''.join(b'\0'+bytes((220,35,55,255))*width for _ in range(height))
    (roms/'02.png').write_bytes(b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>IIBBBBB',width,height,8,6,0,0,0))+chunk(b'IDAT',zlib.compress(pixels))+chunk(b'IEND',b''))
    for i in range(130):(roms/f'game-{i:03}.gb').write_bytes(b'original test data')
    binary=root/'retrorun-launcher';shutil.copy2(launcher,binary);shutil.copy2(service,root/'retrorun-system-service')
    (root/'resources').symlink_to(launcher.parent/'resources',target_is_directory=True)
    (root/'launcher.xml').write_text('<launcher><sleepMinutes>0</sleepMinutes><uiSounds>false</uiSounds><systemAnimations>false</systemAnimations><uiAnimations>false</uiAnimations></launcher>')
    config=root/'systems.cfg';config.write_text('<systemList><system><name>gb</name><fullname>Game Boy</fullname><path>'+str(roms)+'</path><extension>.gb</extension><command>/bin/true %ROM%</command></system></systemList>')
    commands=['Left']+['Down']+['Return','SCREEN browser.bmp','Down','Return','SCREEN text.bmp','PageDown','Escape','Down','Return','SCREEN image.bmp','Return','Down','Return','Escape','Up','y','x','Return','Up','Return','x','Return','Left','Return','SCREEN copied.bmp','x','Down','Down','Return']
    commands+=['Backspace']*6+['TEXT renamed.txt','ACCEPT','SCREEN renamed.bmp','x','Down','Down','Down','Return','Left','Return','x','Down','Return','TEXT created','ACCEPT','x','Up','Up','Up','Return']
    commands+=['Backspace']*7+['TEXT notes.txt','ACCEPT','SCREEN created.bmp','Escape','PageDown','SCREEN paged.bmp']
    script=root/'steps.txt';script.write_text('\n'.join('SCREEN '+str(root/c[7:]) if c.startswith('SCREEN ') else c for c in commands)+'\n')
    env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_RENDER_DRIVER='software',SDL_AUDIODRIVER='dummy',LD_PRELOAD=str(probe),RETRORUN_UI_SCRIPT=str(script),XDG_CACHE_HOME=str(root/'cache'))
    result=subprocess.run([str(binary),str(config)],env=env,capture_output=True,text=True,timeout=45)
    assert result.returncode==0,(result.stdout,result.stderr)
    assert not (destination/'01.txt').exists(),'Rename/delete did not complete'
    assert not (destination/'renamed.txt').exists(),'Delete did not complete'
    assert (destination/'created').is_dir(),'Folder creation did not complete'
    assert (destination/'notes.txt').is_file(),'Text file creation did not complete'
    assert (roms/'01.txt').read_text().startswith('A file viewer'),'Source was modified'
    assert not list(destination.glob('.retrorun-copy-*'))
    # Exercise the real multi-selection clipboard through the controller UI.
    batch=roms/'aaa-batch';batch.mkdir()
    def run_batch(name,steps):
        sequence=root/(name+'.txt');sequence.write_text('\n'.join(steps)+'\n')
        batch_env=dict(env,RETRORUN_UI_SCRIPT=str(sequence))
        outcome=subprocess.run([str(binary),str(config)],env=batch_env,capture_output=True,text=True,timeout=45)
        assert outcome.returncode==0,(outcome.stdout,outcome.stderr)
    enter=['Left']+['Down']+['Return']
    run_batch('batch-copy',enter+['Down','Down','y','Down','y','x','Return','Up','Up','Up','Return','x','Return','Left','Return','WAIT','WAIT','WAIT'])
    assert (batch/'01.txt').is_file() and (batch/'02.png').is_file(),'Multi-file copy failed'
    moved=roms/'bbb-move';moved.mkdir()
    run_batch('batch-move',enter+['Down']*3+['y','Down','y','x','Down','Return','Up','Up','Up','Return','x','Return','Left','Return','WAIT','WAIT','WAIT'])
    assert (moved/'01.txt').is_file() and (moved/'02.png').is_file(),'Multi-file move failed'
    assert not (roms/'01.txt').exists() and not (roms/'02.png').exists(),'Move left original files behind'
    mixed=roms/'000-source';mixed.mkdir();mixed_target=roms/'000-target';mixed_target.mkdir()
    (mixed/'folder/nested').mkdir(parents=True);(mixed/'folder/nested/keep.txt').write_text('nested content')
    (mixed/'single.txt').write_text('single content')
    run_batch('mixed-move',enter+['Return','x','Up','Return','x','Down','Return','Escape','Down','Return','x','Return','Left','Return','WAIT','WAIT','WAIT'])
    assert not list(mixed.iterdir()),'Select all / Move skipped a folder or file'
    assert (mixed_target/'folder/nested/keep.txt').read_text()=='nested content'
    assert (mixed_target/'single.txt').read_text()=='single content'
    before_exit=root/'before-exit.bmp';cancel_exit=root/'cancel-exit.bmp';after_exit=root/'after-exit.bmp'
    run_batch('exit-confirmation',enter+['Down','Down','SCREEN '+str(before_exit),'Escape','Escape','SCREEN '+str(cancel_exit),'Escape','Left','Return','SCREEN '+str(after_exit)])
    assert before_exit.read_bytes()==cancel_exit.read_bytes(),'Cancelling exit lost the file selection or folder'
    assert after_exit.read_bytes()!=before_exit.read_bytes(),'Confirming exit did not return to Tools'
    for image in root.glob('*.bmp'):
        assert image.stat().st_size>640*480*3
        if artifact:pathlib.Path(artifact).mkdir(parents=True,exist_ok=True);shutil.copy2(image,pathlib.Path(artifact)/image.name)
print('Actual 640x480 file browser/text/image/copy/rename/delete/mkdir/create/paging UI passed')
