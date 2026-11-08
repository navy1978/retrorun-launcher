"""Real application/card navigation with test-only file mapping and synthetic ROMs."""
from pathlib import Path
import os,subprocess,sys,tempfile,xml.etree.ElementTree as ET
launcher,script_probe,storage_probe=sys.argv[1:]
cid='a'*32
preview=Path(os.environ['RETRORUN_PREVIEW_DIR']) if os.environ.get('RETRORUN_PREVIEW_DIR') else None
if preview:preview.mkdir(parents=True,exist_ok=True)
with tempfile.TemporaryDirectory(prefix='rr-storage-ui-') as temporary:
    base=Path(temporary)
    def run(name,first=True,second=True,approved=True,commands=(),helper=False,show_second=True):
        root=base/name;root.mkdir();sd1=root/'sd1';sd2=root/'sd2'/cid
        (sd1/'gb').mkdir(parents=True);(sd2/'gb').mkdir(parents=True)
        if first:(sd1/'gb/From SD1.gb').write_bytes(b'original test fixture')
        if second:(sd2/'gb/From SD2.gb').write_bytes(b'original test fixture')
        config=root/'es_systems.cfg';config.write_text('<systemList><system><name>gb</name><fullname>Game Boy</fullname><path>'+str(sd1/'gb')+'</path><extension>.gb</extension><command>/bin/false</command></system></systemList>')
        preferences=root/'launcher.xml';preferences.write_text('<launcher><systemAnimations>false</systemAnimations><uiAnimations>false</uiAnimations><uiSounds>false</uiSounds><sleepMinutes>0</sleepMinutes><approvedReadOnlyCards>'+(cid if approved else '')+'</approvedReadOnlyCards></launcher>')
        descriptor=root/'roots';descriptor.write_text('sd1 '+str(sd1)+'\nsd2 '+str(sd2.parent)+'\n')
        mounts=root/'mounts';mounts.write_text('/dev/mmcblk0p3 '+str(sd1)+' exfat rw 0 0\n'+('/dev/mmcblk1p1 '+str(sd2)+' ext4 ro 0 0\n' if show_second else ''))
        trace=root/'text';script=root/'script';lines=['WAIT','WAIT']+list(commands)
        if preview:lines+=['SCREEN '+str(preview/(name+'.bmp'))]
        script.write_text('\n'.join(lines)+'\n')
        env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_RENDER_DRIVER='software',SDL_AUDIODRIVER='dummy',LD_PRELOAD=storage_probe+':'+script_probe,XDG_CACHE_HOME=str(root/'cache'),RR_TEST_STORAGE_ROOTS=str(descriptor),RR_TEST_STORAGE_MOUNTS=str(mounts),RR_TEST_STORAGE_TEXT=str(trace),RETRORUN_UI_SCRIPT=str(script))
        if helper:
            fake=root/'sd2-helper'
            fake.write_text("#!/usr/bin/python3\nimport sys\nfrom pathlib import Path\np=Path(__file__).with_name('sd2-requests')\nwith p.open('a') as out:out.write(' '.join(sys.argv[1:])+'\\n')\nif sys.argv[1]=='--probe':print('<result status=\"blank\" canFormat=\"true\" token=\"fixture-token\" device=\"/dev/mmcblk1\" bytes=\"67108864\"/>')\nelse:print('<result prepared=\"true\"/>')\n")
            fake.chmod(0o700);env['RR_TEST_SD2_HELPER']=str(fake)
        process=subprocess.run([launcher,str(config)],env=env,capture_output=True,text=True,timeout=25)
        assert process.returncode==0,(name,process.stdout[-1500:],process.stderr[-1500:])
        return trace.read_text(),ET.parse(preferences).getroot(),process.stdout
    text,settings,output=run('both',commands=['Down','Return','WAIT','Return','WAIT'])
    assert 'Choose a game card' in text and 'SD1' in text and 'SD2' in text,(text,output)
    assert 'From SD2' in text and settings.findtext('gameStorage')=='sd2',(text,output)
    text,_,_=run('only-sd1',second=False,commands=['Return','WAIT'])
    assert 'Choose a game card' not in text and 'From SD1' in text,text
    text,_,_=run('only-sd2',first=False,commands=['Return','WAIT'])
    assert 'Choose a game card' not in text and 'From SD2' in text,text
    text,_,_=run('empty',first=False,second=False)
    assert 'Choose a game card' not in text and 'NO SYSTEMS' in text,text
    text,_,_=run('foreign-declined',approved=False,commands=['Escape','WAIT'])
    assert 'COMPATIBLE GAME CARD' in text and 'Choose a game card' not in text,text
    text,settings,_=run('foreign-approved',approved=False,commands=['Left','Return','WAIT'])
    assert 'Choose a game card' in text and cid in settings.findtext('approvedReadOnlyCards'),text
    text,settings,_=run('bios-source',commands=['Right','Right','Right','Right','Return','Up','Return','Down','Down','Return','WAIT'])
    assert 'BIOS SOURCE' in text and settings.findtext('biosStorage')=='sd2',text
    text,_,_=run('prepare-cancelled',helper=True,show_second=False,commands=['Escape','WAIT'])
    assert 'UNFORMATTED SD2' in text,text
    assert (base/'prepare-cancelled/sd2-requests').read_text().splitlines()==['--probe']
    text,_,_=run('prepare-first-confirmation-only',helper=True,show_second=False,commands=['Left','Return','WAIT'])
    assert 'ERASE ALL SD2 DATA?' in text,text
    assert (base/'prepare-first-confirmation-only/sd2-requests').read_text().splitlines()==['--probe']
    text,_,_=run('prepare-confirmed',helper=True,show_second=False,commands=['Left','Return','WAIT','Left','Return','WAIT','WAIT'])
    assert 'SD2 READY' in text,text
    assert (base/'prepare-confirmed/sd2-requests').read_text().splitlines()==['--probe','--format fixture-token']
print('Real app: two/one/zero populated cards, read-only consent and persistent BIOS source PASS')
