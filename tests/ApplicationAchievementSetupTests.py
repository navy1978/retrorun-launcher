"""Real SDL Configure/Cancel -> account settings -> login -> Activity return."""
import os,sys,tempfile,subprocess,shutil,json
from pathlib import Path
launcher,probe=map(Path,sys.argv[1:])
for scenario in ('missing','expired','cancel'):
 with tempfile.TemporaryDirectory(prefix='retrorun-achievement-setup-') as temporary:
  root=Path(temporary);binary=root/'retrorun-launcher';shutil.copy2(launcher,binary)
  (root/'resources').symlink_to(launcher.parent/'resources',target_is_directory=True)
  capture=root/'requests.jsonl';helper=root/'retrorun-system-service'
  helper.write_text('''#!/usr/bin/python3
import json,sys,os
from pathlib import Path
args=dict(zip(sys.argv[1::2],sys.argv[2::2]));body=sys.stdin.read()
with Path(CAPTURE).open('a') as output: output.write(json.dumps({'args':args,'body':body})+'\\n')
op=args['--operation'];expired=os.getenv('RETRORUN_SETUP_EXPIRED')=='1';marker=Path(CAPTURE).with_suffix('.logged-in')
if op=='achievements-status': print('<systemResult configured="'+('true' if expired else 'false')+'" enabled="true"/>')
elif op=='achievements-login':
 marker.write_text('logged-in')
 print('<systemResult configured="true" enabled="true" username="FixtureUser"/>')
elif op=='achievements-games':
 if expired and not marker.exists():
  print('<systemResult authRequired="true" error="RetroAchievements session expired; sign in again"/>');sys.exit(1)
 print('<systemResult more="false" next="81"/>')
else: raise RuntimeError('Unexpected operation: '+op)
'''.replace('CAPTURE',repr(str(capture))));helper.chmod(0o700)
  cfg=root/'retrorun.cfg';cfg.write_text('retrorun_aspect_ratio = auto\n');original=cfg.read_bytes()
  config=root/'systems.xml';config.write_text(f'<systemList><system><name>gb</name><path>{root}/roms</path><extension>.gb</extension><retrorun><core>fixture.so</core><config>{cfg}</config></retrorun></system></systemList>')
  (root/'launcher.xml').write_text('<launcher><sleepMinutes>0</sleepMinutes><uiSounds>false</uiSounds></launcher>')
  env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_RENDER_DRIVER='software',SDL_AUDIODRIVER='dummy',LD_PRELOAD=str(probe),RETRORUN_PROBE_ACHIEVEMENT_SETUP='1',RETRORUN_SETUP_EXPIRED='1' if scenario=='expired' else '0',XDG_CACHE_HOME=str(root/'cache'))
  if scenario=='cancel':env['RETRORUN_PROBE_SETUP_CANCEL']='1'
  result=subprocess.run([str(binary),str(config)],env=env,capture_output=True,text=True,timeout=30)
  assert result.returncode==0,(scenario,result.stdout,result.stderr)
  requests=[json.loads(line) for line in capture.read_text().splitlines()];ops=[r['args']['--operation'] for r in requests]
  expected=['achievements-status','achievements-games']*2+['achievements-login','achievements-games'] if scenario=='expired' else ['achievements-status']*2+([] if scenario=='cancel' else ['achievements-login','achievements-games'])
  assert ops==expected,(scenario,ops)
  if scenario!='cancel':
   import xml.etree.ElementTree as ET
   login=next(r for r in requests if r['args']['--operation']=='achievements-login')
   assert ET.fromstring(login['body']).attrib==dict(username='FixtureUser',password='FixturePassword')
  assert all('FixturePassword' not in str(r['args']) for r in requests),'Password reached argv'
  assert 'FixturePassword' not in result.stdout+result.stderr,'Password leaked to logs'
  assert cfg.read_bytes()==original,'SDL frontend rewrote OS-owned configuration'
print('Missing/expired account prompts, Cancel, Configure to Tools, secret login and Activity return passed')
