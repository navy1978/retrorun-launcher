"""Real SDL application, synthetic ROM names only; no game/runtime execution."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile

launcher, probe = sys.argv[1:]
with tempfile.TemporaryDirectory(prefix="retrorun-navigation-") as temporary:
    root=Path(temporary)
    systems=[]
    for system in ("gb","nes"):
        directory=root/system;directory.mkdir()
        for index in range(1000):
            (directory/("Game%04d." % index+system)).touch()
        systems.append("<system><name>"+system+"</name><fullname>"+system.upper()+"</fullname><path>"+str(directory)+"</path><extension>."+system+"</extension><command>/bin/false</command></system>")
    config=root/"es_systems.cfg";config.write_text("<systemList>"+"".join(systems)+"</systemList>")
    (root/"launcher.xml").write_text("<launcher><uiSounds>false</uiSounds><showMetadata>false</showMetadata><systemAnimations>false</systemAnimations><sleepMinutes>0</sleepMinutes></launcher>")
    env=dict(os.environ,SDL_VIDEODRIVER="dummy",SDL_RENDER_DRIVER="software",SDL_AUDIODRIVER="dummy",LD_PRELOAD=probe,
             RETRORUN_PROBE_NAVIGATION="1",XDG_CACHE_HOME=str(root/"cache"))
    result=subprocess.run([launcher,str(config)],env=env,capture_output=True,text=True,timeout=20)
    assert result.returncode==0 and "Application tab reset, hierarchy, paging and modal navigation passed" in result.stdout,(result.stdout,result.stderr)
    assert "Releasing launcher process" not in result.stdout,"Navigation launched a game"
print("1000 games/system: real tab reset, shoulders/page, hierarchy and modal precedence passed")
