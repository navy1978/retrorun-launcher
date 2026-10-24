"""Real SDL Settings/network navigation with a synthetic on-demand backend."""
import os,sys,tempfile,subprocess,shutil
from pathlib import Path
launcher,probe=map(Path,sys.argv[1:])
with tempfile.TemporaryDirectory(prefix='retrorun-network-settings-') as temporary:
    root=Path(temporary);binary=root/'retrorun-launcher';shutil.copy2(launcher,binary)
    (root/'resources').symlink_to(launcher.parent/'resources',target_is_directory=True)
    requests=root/'requests.txt';helper=root/'retrorun-system-service'
    helper.write_text('''#!/usr/bin/python3
import sys
from pathlib import Path
args=dict(zip(sys.argv[1::2],sys.argv[2::2]));op=args['--operation']
with Path(REQUESTS).open('a') as output:output.write(op+'\\n')
assert op in ('wifi-status','wifi-power','wifi-scan')
print('<systemResult powered="true"><network id="/net/connman/service/fixture" name="Test network" state="ready" strength="80" security="none" remembered="true"/></systemResult>')
'''.replace('REQUESTS',repr(str(requests))));helper.chmod(0o700)
    config=root/'systems.xml';config.write_text('<systemList/>')
    (root/'launcher.xml').write_text('<launcher><sleepMinutes>0</sleepMinutes><uiSounds>false</uiSounds><systemAnimations>false</systemAnimations><uiAnimations>false</uiAnimations></launcher>')
    env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_RENDER_DRIVER='software',SDL_AUDIODRIVER='dummy',LD_PRELOAD=str(probe),RETRORUN_PROBE_NETWORK_SETTINGS='1',XDG_CACHE_HOME=str(root/'cache'))
    result=subprocess.run([str(binary),str(config)],env=env,capture_output=True,text=True,timeout=15)
    assert result.returncode==0,(result.stdout,result.stderr)
    assert requests.read_text().splitlines()==['wifi-status','wifi-power','wifi-scan','wifi-status'],requests.read_text()
print('Settings Internet entry, radio actions, modal ownership and Back/reopen restoration passed at 640x480')
