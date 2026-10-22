"""Real SDL Activity account-token browse, modal ownership and badge selection."""
import os,sys,tempfile,subprocess,shutil,json,base64
from pathlib import Path
launcher,probe=map(Path,sys.argv[1:])
with tempfile.TemporaryDirectory(prefix='retrorun-achievements-ui-') as temporary:
 root=Path(temporary);binary=root/'retrorun-launcher';shutil.copy2(launcher,binary)
 (root/'resources').symlink_to(launcher.parent/'resources',target_is_directory=True)
 badge=root/'badge.png';badge.write_bytes(base64.b64decode('iVBORw0KGgoAAAANSUhEUgAAAAIAAAACCAYAAABytg0kAAAAEUlEQVR4nGP4f8DhPwgzwBgAbMoL+QzSx0EAAAAASUVORK5CYII='))
 capture=root/'requests.jsonl';helper=root/'retrorun-system-service'
 helper.write_text('''#!/usr/bin/python3
import json,sys
from pathlib import Path
args=dict(zip(sys.argv[1::2],sys.argv[2::2]))
with Path(CAPTURE).open('a') as output: output.write(json.dumps(args)+'\\n')
op=args['--operation']
if op=='achievements-status': print('<systemResult enabled="true" configured="true" username="FixtureUser"/>')
elif op=='achievements-games': print('<systemResult more="false" next="4"><game id="100" title="Fixture Game" system="Game Boy" total="2" earned="1" hardcore="0"/></systemResult>')
elif op=='achievements-trophies': print('<systemResult><trophy id="1" title="Obtained trophy" description="A completed challenge" points="5" badge="00123" unlocked="true"/><trophy id="2" title="Locked trophy" description="A challenge still to complete" points="10" badge="00124_lock" unlocked="false"/></systemResult>')
elif op=='achievements-badge': print('<systemResult preview="'+BADGE+'"/>')
else: raise RuntimeError('Unexpected operation: '+op)
'''.replace('CAPTURE',repr(str(capture))).replace('BADGE',repr(str(badge))))
 helper.chmod(0o700)
 cfg=root/'retrorun.cfg';cfg.write_text('retrorun_achievements_username = FixtureUser\nretrorun_achievements_token = FIXTURE_TOKEN\n')
 original=cfg.read_bytes();config=root/'systems.xml';config.write_text(f'<systemList><system><name>gb</name><path>{root}/roms</path><extension>.gb</extension><retrorun><core>fixture.so</core><config>{cfg}</config></retrorun></system></systemList>')
 (root/'launcher.xml').write_text('<launcher><sleepMinutes>0</sleepMinutes><uiSounds>false</uiSounds></launcher>')
 env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_RENDER_DRIVER='software',SDL_AUDIODRIVER='dummy',LD_PRELOAD=str(probe),RETRORUN_PROBE_ACHIEVEMENTS='1',XDG_CACHE_HOME=str(root/'cache'))
 result=subprocess.run([str(binary),str(config)],env=env,capture_output=True,text=True,timeout=25)
 assert result.returncode==0,(result.stdout,result.stderr)
 requests=[json.loads(line) for line in capture.read_text().splitlines()];ops=[r['--operation'] for r in requests]
 assert ops.count('achievements-status')==1 and ops.count('achievements-games')==1,ops
 assert ops.count('achievements-trophies')==2,ops
 badges=[r['--badge'] for r in requests if r['--operation']=='achievements-badge']
 assert '00123' in badges and '00124_lock' in badges,badges
 assert all('key' not in r for r in requests),requests
 assert cfg.read_bytes()==original,'UI changed shared account config'
 assert 'FIXTURE_TOKEN' not in result.stdout+result.stderr+capture.read_text(),'Token reached UI IPC/logs'
print('Real SDL Activity, locked/unlocked badge previews, refresh and modal ownership passed')
