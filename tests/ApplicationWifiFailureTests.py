"""Wrong-password recovery and Back during a stalled connection; no real radio."""
import os,pathlib,shutil,struct,subprocess,sys,tempfile
launcher,probe=map(lambda p:pathlib.Path(p).resolve(),sys.argv[1:])
with tempfile.TemporaryDirectory(prefix='retrorun-wifi-failure-') as d:
 r=pathlib.Path(d);shutil.copy2(launcher,r/'retrorun-launcher');(r/'resources').symlink_to(launcher.parent/'resources')
 (r/'systems.xml').write_text('<systemList/>');(r/'launcher.xml').write_text('<launcher><animationLevel>off</animationLevel><uiSounds>false</uiSounds></launcher>')
 helper=r/'retrorun-system-service';helper.write_text('''#!/usr/bin/python3
import os,sys,time,pathlib
r=pathlib.Path(__file__).parent
op=sys.argv[sys.argv.index('--operation')+1]
if op=='wifi-connect':
 entered=sys.stdin.readline().strip()
 if entered=='wrong':
  (r/'wrong').touch();print('<systemResult error="Incorrect Wi-Fi password"/>');sys.exit(1)
 if entered=='wrong-fixed':
  (r/'corrected').touch()
  print('<systemResult powered="true"><network id="/net/connman/service/fixture" name="Test network" state="ready" strength="80" security="psk" remembered="true"/></systemResult>');sys.exit(0)
 if (r/'failed').exists():
  (r/'worker.pid').write_text(str(os.getpid()));time.sleep(30)
 (r/'failed').touch();print('<systemResult error="Connection failed; check password and signal"/>');sys.exit(1)
print('<systemResult powered="true"><network id="/net/connman/service/fixture" name="Test network" state="idle" strength="80" security="psk" remembered="true"/></systemResult>')
''');helper.chmod(0o700)
 access=r/'retrorun-network-access';access.write_text('''#!/usr/bin/python3
import pathlib,sys
r=pathlib.Path(__file__).parent
if sys.argv[1]=='samba-password':
 password=sys.stdin.readline().strip()
 if len(password)<8:
  (r/'samba-rejected').touch()
  print('<systemResult error="Password must be 8 to 64 characters"/>')
  sys.exit(1)
 if password=='short-fixed':
  (r/'samba-corrected').touch()
print('<systemResult hostname="retrorun-test" address="192.0.2.10" ssh="true" discoveryAvailable="true" sambaAvailable="true"/>')
''');access.chmod(0o700)
 steps=['Left','Return','Down','Down','Return','Down','Return','PAUSE 500','Down','Down','Return','PAUSE 500',
        'Down','Down','Down','Down','Down','Return','TEXT short','ACCEPT','PAUSE 500','TEXT -fixed','ACCEPT','PAUSE 500','Escape',
        'Down','Down','Down','Return','SCREEN detail.bmp','Return','PAUSE 500','SCREEN error.bmp','Return','PAUSE 500','Escape','SCREEN network.bmp','Down','Down','Down','Return','Down','Return','TEXT wrong','ACCEPT','PAUSE 3100','SCREEN validation.bmp','TEXT -fixed','ACCEPT','PAUSE 500','SCREEN corrected.bmp','Escape','Escape','SCREEN settings.bmp']
 script=r/'steps';script.write_text('\n'.join('SCREEN '+str(r/s[7:]) if s.startswith('SCREEN ') else s for s in steps)+'\n')
 env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_RENDER_DRIVER='software',SDL_AUDIODRIVER='dummy',LD_PRELOAD=str(probe),RETRORUN_UI_SCRIPT=str(script))
 run=subprocess.run([str(r/'retrorun-launcher'),str(r/'systems.xml')],env=env,capture_output=True,text=True,timeout=35)
 assert run.returncode==0,(run.stdout,run.stderr)
 def rows(name,first,last):
  b=(r/name).read_bytes();off=struct.unpack_from('<I',b,10)[0];w,h=struct.unpack_from('<ii',b,18);bits=struct.unpack_from('<H',b,28)[0];stride=((w*bits+31)//32)*4
  return b''.join(b[off+(abs(h)-1-y if h>0 else y)*stride:off+(abs(h)-1-y if h>0 else y)*stride+w*bits//8] for y in range(first,last))
 assert (r/'samba-rejected').exists() and (r/'samba-corrected').exists(),'A rejected Samba password could not be corrected in the same field'
 assert (r/'wrong').exists() and (r/'corrected').exists(),'A rejected password could not be corrected in the same field'
 assert rows('validation.bmp',150,260)!=rows('corrected.bmp',150,260),'Validation did not retain the password editor'
 assert (r/'failed').exists(),'Connect was not exercised'
 assert rows('detail.bmp',65,115)==rows('error.bmp',65,115),'Authentication failure lost the network detail/retry screen'
 assert (r/'worker.pid').exists(),'Retry was not exercised'
 try:os.kill(int((r/'worker.pid').read_text()),0)
 except ProcessLookupError:pass
 else:raise AssertionError('Back left the blocked network worker running')
 assert rows('network.bmp',426,444)!=rows('settings.bmp',426,444),'Back did not return from networking to Settings'
print('Samba and Wi-Fi password correction in the same editor and Back from stalled Wi-Fi passed')
