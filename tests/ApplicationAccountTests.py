"""Real SDL masked account entry -> stdin IPC; synthetic account, no network."""
import os,sys,tempfile,subprocess,shutil,json
from pathlib import Path
launcher,probe=map(Path,sys.argv[1:])
with tempfile.TemporaryDirectory(prefix="retrorun-account-ui-") as temporary:
    root=Path(temporary);binary=root/"retrorun-launcher";shutil.copy2(launcher,binary)
    (root/"resources").symlink_to(launcher.parent/"resources",target_is_directory=True)
    capture=root/"capture.json";helper=root/"retrorun-system-service"
    helper.write_text("""#!/usr/bin/python3
import json,sys
from pathlib import Path
args=dict(zip(sys.argv[1::2],sys.argv[2::2]))
if args['--operation']=='achievements-login':
 Path(CAPTURE).write_text(json.dumps({'argv':sys.argv[1:],'stdin':sys.stdin.read()}))
 print('<systemResult enabled="true" configured="true" username="FixtureUser"/>')
else:
 print('<systemResult enabled="false" configured="false" username=""/>')
""".replace('CAPTURE',repr(str(capture))))
    helper.chmod(0o700)
    cfg=root/"retrorun.cfg";cfg.write_text('retrorun_aspect_ratio = auto\n')
    config=root/"systems.xml";config.write_text(f'<systemList><system><name>gb</name><path>{root}/roms</path><extension>.gb</extension><retrorun><core>fixture.so</core><config>{cfg}</config></retrorun></system></systemList>')
    (root/"launcher.xml").write_text('<launcher><sleepMinutes>0</sleepMinutes><uiSounds>false</uiSounds></launcher>')
    env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_RENDER_DRIVER='software',SDL_AUDIODRIVER='dummy',LD_PRELOAD=str(probe),RETRORUN_PROBE_ACCOUNT='1',XDG_CACHE_HOME=str(root/'cache'))
    result=subprocess.run([str(binary),str(config)],env=env,capture_output=True,text=True,timeout=25)
    assert result.returncode==0,(result.stdout,result.stderr)
    data=json.loads(capture.read_text());assert 'FixturePassword' not in repr(data['argv']),data['argv']
    import xml.etree.ElementTree as ET
    account=ET.fromstring(data['stdin']);assert account.attrib==dict(username='FixtureUser',password='FixturePassword'),account.attrib
    assert 'FixturePassword' not in result.stdout+result.stderr,'Secret leaked to logs'
    assert cfg.read_text()=='retrorun_aspect_ratio = auto\n','UI rewrote OS-owned configuration'
print('Real account UI, masked text entry and secret stdin transport passed')
