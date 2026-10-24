"""Real GUI and real library helper with synthetic names; never launch a game."""
import os
from pathlib import Path
import subprocess,sys,tempfile
launcher,probe=sys.argv[1:]
with tempfile.TemporaryDirectory(prefix="retrorun-search-ui-") as temporary:
    root=Path(temporary);systems=[]
    for name in ("gb","nes"):
        directory=root/name;directory.mkdir()
        (directory/('Puzzle Test.'+name)).touch()
        systems.append(f'<system><name>{name}</name><fullname>{name.upper()}</fullname><path>{directory}</path><extension>.{name}</extension><command>/bin/false</command></system>')
    config=root/'es_systems.cfg';config.write_text('<systemList>'+''.join(systems)+'</systemList>')
    (root/'launcher.xml').write_text('<launcher><uiSounds>false</uiSounds><systemAnimations>false</systemAnimations><uiAnimations>false</uiAnimations><sleepMinutes>0</sleepMinutes></launcher>')
    env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_RENDER_DRIVER='software',SDL_AUDIODRIVER='dummy',LD_PRELOAD=probe,RETRORUN_PROBE_SEARCH='1',XDG_CACHE_HOME=str(root/'cache'))
    result=subprocess.run([launcher,str(config)],env=env,capture_output=True,text=True,timeout=20)
    assert result.returncode==0 and 'Application global search, controller text entry and modal ownership passed' in result.stdout,(result.stdout,result.stderr)
    assert 'Launching:' not in result.stdout and 'Releasing launcher process' not in result.stdout,'Text entry launched a game'
    import xml.etree.ElementTree as ET
    index=next((root/'cache').rglob('search-*.xml'))
    assert len(ET.parse(index).getroot().findall('game'))==2,'Global index lost a system'
print('Real GUI search, cross-system results, controller A/X and START/SELECT modal ownership passed')
