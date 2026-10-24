"""Regression uses a simulated SDL controller, with no key after the B hold."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile
launcher,probe=sys.argv[1:]
with tempfile.TemporaryDirectory(prefix='retrorun-controller-exit-') as temporary:
    root=Path(temporary);roms=root/'gb';roms.mkdir();(roms/'Fixture.gb').touch()
    config=root/'es_systems.cfg'
    config.write_text('<systemList><system><name>gb</name><fullname>Game Boy</fullname><path>'+str(roms)+'</path><extension>.gb</extension><command>/bin/false</command></system></systemList>')
    (root/'launcher.xml').write_text('<launcher><uiSounds>false</uiSounds><systemAnimations>false</systemAnimations><uiAnimations>false</uiAnimations><sleepMinutes>0</sleepMinutes></launcher>')
    env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_RENDER_DRIVER='software',SDL_AUDIODRIVER='dummy',LD_PRELOAD=probe,XDG_CACHE_HOME=str(root/'cache'))
    result=subprocess.run([launcher,str(config)],env=env,capture_output=True,text=True,timeout=10)
    assert result.returncode==0 and 'Controller B hold presents Diagnostics without another input event' in result.stdout,(result.stdout,result.stderr)
