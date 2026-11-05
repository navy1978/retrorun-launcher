"""Real SDL Systems->game->slot->normal supervisor pipeline; synthetic data only."""
import os, sys, tempfile, subprocess, time, struct, zlib
from pathlib import Path
launcher, probe = map(Path, sys.argv[1:])
with tempfile.TemporaryDirectory(prefix="retrorun-slot-ui-") as temporary:
    root=Path(temporary);rom=root/"Fixture.gb";rom.write_bytes(b"synthetic fixture")
    # Modal ownership compares stable pixels; asynchronous missing-cover arrival
    # is exercised separately by VintageCoverTests. Use a real cover here.
    def chunk(kind,data):return struct.pack('>I',len(data))+kind+data+struct.pack('>I',zlib.crc32(kind+data))
    (root/'cover.png').write_bytes(b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>IIBBBBB',1,1,8,6,0,0,0))+chunk(b'IDAT',zlib.compress(b'\0\0\xb4\xd2\xff'))+chunk(b'IEND',b''))
    (root/'gamelist.xml').write_text('<gameList><game><path>./Fixture.gb</path><name>Fixture</name><image>./cover.png</image></game></gameList>')
    core=root/"fixture.so";core.write_bytes(b"not an emulator")
    output=root/"argv.txt";runtime=root/"fake-runtime"
    runtime.write_text('#!/bin/sh\nprintf "%s\\n" "$@" > "'+str(output)+'"\n');runtime.chmod(0o700)
    config=root/"systems.xml"
    config.write_text(f"<systemList><system><name>gb</name><path>{root}</path><extension>.gb</extension><retrorun><executable>{runtime}</executable><core>{core}</core><saveDirectory>{root}</saveDirectory></retrorun></system></systemList>")
    (root/"activity.xml").write_text(f'<activity version="1"><game system="gb" path="{rom}" launched="123" count="1"/></activity>')
    (root/"launcher.xml").write_text('<launcher><uiSounds>false</uiSounds><sleepMinutes>0</sleepMinutes></launcher>')
    (root/"Fixture.rrstate.auto").write_bytes(b"old slot 1");os.utime(root/"Fixture.rrstate.auto",(100,100))
    (root/"Fixture.rrstate.auto2").write_bytes(b"newest slot 3")
    env=dict(os.environ,SDL_VIDEODRIVER="dummy",SDL_RENDER_DRIVER="software",SDL_AUDIODRIVER="dummy",LD_PRELOAD=str(probe),RETRORUN_PROBE_SLOTS=str(output),XDG_CACHE_HOME=str(root/"cache"))
    result=subprocess.run([str(launcher),str(config),'--resume','gb',str(rom),'--resume-section','systems'],env=env,capture_output=True,text=True,timeout=20)
    assert result.returncode==0,(result.stdout,result.stderr)
    args=output.read_text().splitlines();at=args.index('--resume-slot');assert args[at+1]=='3',args
    assert args[-2:]==[str(core),str(rom)],args
    assert (root/"Fixture.rrstate.auto").read_bytes()==b"old slot 1"
    assert (root/"Fixture.rrstate.auto2").read_bytes()==b"newest slot 3"
    output.unlink()
    latest=root/"Fixture.rrstate.auto.latest";latest.write_bytes(b"latest fixture")
    result=subprocess.run([str(launcher),str(config),'--resume','gb',str(rom)],env=dict(env,RETRORUN_PROBE_SLOT_LATEST='1'),capture_output=True,text=True,timeout=15)
    assert result.returncode==0,(result.stdout,result.stderr)
    args=output.read_text().splitlines();at=args.index('--resume-slot');assert args[at+1]=='4',args
    latest.unlink();output.unlink()
    fresh_env=dict(env,RETRORUN_PROBE_SLOT_FRESH='1')
    result=subprocess.run([str(launcher),str(config),'--resume','gb',str(rom)],env=fresh_env,capture_output=True,text=True,timeout=15)
    assert result.returncode==0,(result.stdout,result.stderr)
    args=output.read_text().splitlines();assert '--start-new' in args and '--resume-slot' not in args,args
    assert (root/"Fixture.rrstate.auto").read_bytes()==b"old slot 1"
    output.unlink();(root/"Fixture.rrstate.auto").unlink();(root/"Fixture.rrstate.auto2").unlink()
    result=subprocess.run([str(launcher),str(config),'--resume','gb',str(rom)],env=env,capture_output=True,text=True,timeout=15)
    assert result.returncode==0,(result.stdout,result.stderr)
    args=output.read_text().splitlines();assert '--resume-slot' not in args and '--start-new' not in args,args
print('Systems game launch with/without saved slots: modal ownership, navigation, actual supervisor argv and state preservation passed')
