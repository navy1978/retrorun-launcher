"""Real controller-driven diagnostic report is read-only; no network calls."""
import os,sys,tempfile,subprocess,shutil
from pathlib import Path
launcher,probe=map(Path,sys.argv[1:])
with tempfile.TemporaryDirectory(prefix='rr-network-diagnostic-ui-') as temporary:
    root=Path(temporary);binary=root/'retrorun-launcher';shutil.copy2(launcher,binary)
    (root/'resources').symlink_to(launcher.parent/'resources',target_is_directory=True)
    calls=root/'calls';helper=root/'retrorun-system-service'
    helper.write_text("#!/usr/bin/python3\nimport sys\nfrom pathlib import Path\nargs=dict(zip(sys.argv[1::2],sys.argv[2::2]))\nwith Path("+repr(str(calls))+").open('a') as f:f.write(args['--operation']+'\\n')\nprint('<systemResult wifi=\"true\" powered=\"true\" localIp=\"192.0.2.2\" publicIp=\"198.51.100.7\"><network id=\"fixture\" name=\"Fixture Wi-Fi\" state=\"online\" strength=\"88\"/></systemResult>')\n")
    helper.chmod(0o700)
    config=root/'systems.xml';config.write_text('<systemList/>')
    (root/'launcher.xml').write_text('<launcher><sleepMinutes>0</sleepMinutes><uiSounds>false</uiSounds></launcher>')
    commands=['Left','Up','Up','Up','Up','Up','Up','Return','Down','Down','Down','Return','WAIT','WAIT','SCREEN '+str(root/'report.bmp'),'Return','Down','Return','x','WAIT','SCREEN '+str(root/'unchanged.bmp'),'Escape','Return','WAIT','WAIT','Escape','Escape']
    script=root/'steps';script.write_text('\n'.join(commands)+'\n')
    env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_RENDER_DRIVER='software',SDL_AUDIODRIVER='dummy',LD_PRELOAD=str(probe),RETRORUN_UI_SCRIPT=str(script),XDG_CACHE_HOME=str(root/'cache'))
    result=subprocess.run([str(binary),str(config)],env=env,capture_output=True,text=True,timeout=30)
    assert result.returncode==0,(result.stdout,result.stderr)
    assert calls.read_text().splitlines()==['network-diagnostics','network-diagnostics'],'Diagnostic report attempted a setting change or lost its parent selection'
    assert (root/'report.bmp').read_bytes()==(root/'unchanged.bmp').read_bytes(),'Read-only report changed after selection controls'
print('Network diagnostic read-only UI and Back/reopen navigation passed at 640x480')
