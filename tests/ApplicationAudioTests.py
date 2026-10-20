"""Real GUI audio/modal regression with synthetic storage and SDL dummy drivers."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile

launcher, probe, library = sys.argv[1:]
for enabled in (False, True):
    with tempfile.TemporaryDirectory(prefix='retrorun-application-probe-') as temporary:
        root = Path(temporary)
        (root/'roms').mkdir()
        (root/'roms/fixture.gb').touch()
        config = root/'es_systems.cfg'
        config.write_text('<systemList><system><name>gb</name><fullname>Game Boy</fullname>'
            '<path>'+str(root/'roms')+'</path><extension>.gb</extension><command>/bin/false</command></system></systemList>')
        settings = root/'launcher.xml'
        settings.write_text('<launcher><uiSounds>'+str(enabled).lower()+'</uiSounds><sleepMinutes>0</sleepMinutes></launcher>')
        env = dict(os.environ, SDL_VIDEODRIVER='dummy', SDL_RENDER_DRIVER='software', SDL_AUDIODRIVER='dummy',
            LD_PRELOAD=probe, LD_LIBRARY_PATH=library+':'+os.environ.get('LD_LIBRARY_PATH',''),
            XDG_CACHE_HOME=str(root/'cache'), RETRORUN_PROBE_AUDIO=str(int(enabled)))
        result = subprocess.run([launcher,str(config)],env=env,capture_output=True,text=True,timeout=15)
        assert result.returncode == 0 and 'Application UI Audio and modal focus probe passed' in result.stdout, (result.stdout,result.stderr)
        assert ('<uiSounds>'+str(not enabled).lower()+'</uiSounds>') in settings.read_text(), 'Real UI toggle was not persisted'
print('Initial OFF/ON, actual Settings toggle, Credits re-entry/stop and modal shortcuts passed')
