"""Actual SDL tab animation across all four sections, both directions, at 640x480."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile
launcher,probe=sys.argv[1:]
with tempfile.TemporaryDirectory(prefix='retrorun-tabs-') as temporary:
    root=Path(temporary);roms=root/'gb';roms.mkdir();(roms/'Fixture.gb').touch()
    config=root/'es_systems.cfg'
    config.write_text('<systemList><system><name>gb</name><fullname>Game Boy</fullname><path>'+str(roms)+'</path><extension>.gb</extension><command>/bin/false</command></system></systemList>')
    for transition in ('slide','fade','rotate'):
        (root/'launcher.xml').write_text('<launcher><uiSounds>false</uiSounds><systemAnimations>true</systemAnimations><systemTransition>'+transition+'</systemTransition><sleepMinutes>0</sleepMinutes></launcher>')
        env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_RENDER_DRIVER='software',SDL_AUDIODRIVER='dummy',
                 LD_PRELOAD=probe,RETRORUN_PROBE_TABS='1',XDG_CACHE_HOME=str(root/'cache'))
        result=subprocess.run([launcher,str(config)],env=env,capture_output=True,text=True,timeout=20)
        assert result.returncode==0 and 'Application tab animation, wraparound and fixed shell passed' in result.stdout,(transition,result.stdout,result.stderr)
        assert 'Releasing launcher process' not in result.stdout
print('Slide, Fade, Rotate: real application frames change; navigation/footer remain static; four tabs and wraparound pass')
