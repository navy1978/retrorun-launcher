"""Console backup catalog, category boundaries and interrupted-restore safety."""
import os,pathlib,subprocess,sys,tempfile,xml.etree.ElementTree as ET,hashlib,time,signal,json
service=pathlib.Path(sys.argv[1]).resolve()
with tempfile.TemporaryDirectory(prefix='rr-backup-manager-') as temporary:
 base=pathlib.Path(temporary);games=base/'games';settings=base/'config/launcher';runtime=settings.parent/'retrorun'
 for p in (games/'saves',games/'states',games/'bios',games/'screenshots',settings,runtime):p.mkdir(parents=True)
 originals={games/'saves/game.srm':b'sram',games/'saves/game.rrstate.auto':b'slot',games/'saves/game.rrstate.auto.png':b'preview',games/'states/second.state':b'second',settings/'launcher.xml':b'<launcher/>',settings/'activity.xml':b'<activity/>',runtime/'retrorun.cfg':b'aspect=auto'}
 for p,data in originals.items():p.write_bytes(data)
 (settings/'unrelated-secret').write_text('not part of a backup');(games/'bios/example.bin').write_bytes(b'optional')
 common={'root':games,'preferences':settings,'config':settings.parent/'rclone/rclone.conf'}
 def run(op,ok=True,env=None,**kw):
  args=[str(service),'--operation',op]
  for k,v in dict(common,**kw).items():args+=['--'+k.replace('_','-'),str(v)]
  p=subprocess.run(args,capture_output=True,text=True,env=dict(os.environ,**(env or {})),timeout=25)
  response='\n'.join(line for line in p.stdout.splitlines() if not line.startswith('RETRORUN_'))
  node=ET.fromstring(response);assert (p.returncode==0)==ok,(op,p.stdout,p.stderr);return node
 out=run('backup-create',value='saves,states,runtime,launcher');item=out.find('backup');assert item is not None
 key=item.get('id');bundle=next((games/'backups').glob('backup-*'));manifest=ET.parse(bundle/'manifest.xml').getroot()
 paths={n.get('path') for n in manifest.findall('file')}
 assert 'saves/game.srm' in paths and 'saves/game.rrstate.auto' not in paths
 assert 'states/saves/game.rrstate.auto' in paths and 'states/saves/game.rrstate.auto.png' in paths
 assert 'states/states/second.state' in paths and 'launcher/activity.xml' in paths
 assert not any('secret' in p or p.startswith('bios/') for p in paths)
 assert manifest.get('version')=='1' and manifest.get('layout')=='categories-v1'
 listed=run('backup-list').findall('backup');assert len(listed)==1 and listed[0].get('id')==key
 assert not any('manifest' in v or '/' in v for k,v in listed[0].attrib.items() if k=='id')
 check=run('backup-check',key=key);assert check.get('valid')=='true' and int(check.get('verified'))==len(originals)
 run('backup-restore-managed',manifest=bundle/'manifest.xml',key='0'*64,path='saves',ok=False)
 assert all(p.read_bytes()==v for p,v in originals.items()),'changed-manifest guard modified live data'
 for p in originals:p.write_bytes(b'changed')
 failed=run('backup-apply',key=key,overwrite='true',path='saves,states,launcher,runtime',env={'RETRORUN_TEST_RESTORE_FAIL_AFTER':'2'},ok=False)
 assert all(p.read_bytes()==b'changed' for p in originals),('transaction rollback failed',failed.attrib,[(str(p),p.read_bytes()) for p in originals])
 assert not (settings.parent/'retrorun-backup/restore-journal.xml').exists()
 restored=run('backup-apply',key=key,overwrite='true',path='saves,states,launcher,runtime')
 assert all(p.read_bytes()==v for p,v in originals.items()) and restored.get('restart')=='true'
 assert not list(games.rglob('.retrorun-restore-stage-*'))
 # A killed worker leaves a durable journal; recovery is idempotent and needs
 # the same game-storage identity before touching any destination.
 for p in originals:p.write_bytes(b'before power loss')
 args=[str(service),'--operation','backup-apply','--key',key,'--overwrite','true','--path','saves,states,launcher,runtime']
 for k,v in common.items():args+=['--'+k,str(v)]
 process=subprocess.Popen(args,env=dict(os.environ,RETRORUN_TEST_RESTORE_PAUSE_AFTER='2'),stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
 stopped=False
 for _ in range(300):
  status=pathlib.Path('/proc/'+str(process.pid)+'/status')
  if status.exists() and 'T (stopped)' in status.read_text():stopped=True;break
  if process.poll() is not None:break
  time.sleep(.01)
 assert stopped,'restore did not reach interruption fixture';process.kill();process.wait(timeout=5)
 journal=settings.parent/'retrorun-backup/restore-journal.xml';assert journal.exists()
 marker=games/'.retrorun-backup-volume';identity=marker.read_text();marker.write_text('0'*24)
 run('backup-recover',ok=False);assert journal.exists();marker.write_text(identity)
 run('backup-recover');run('backup-recover')
 assert all(p.read_bytes()==b'before power loss' for p in originals)
 run('backup-apply',key=key,overwrite='true',path='saves,states,launcher,runtime')
 # Validation failure never changes live data, and verification aggregates damage.
 payload=bundle/'files/saves/game.srm';saved=payload.read_bytes();payload.write_bytes(b'bad!')
 missing=bundle/'files/states/states/second.state';missing.unlink()
 check=run('backup-check',key=key);assert check.get('valid')=='false' and check.get('missing')=='1' and check.get('mismatched')=='1'
 run('backup-apply',key=key,overwrite='true',path='saves,states',ok=False)
 assert all(p.read_bytes()==v for p,v in originals.items())
 # Malformed old backups remain discoverable/deletable, without breaking others.
 bad=games/'backups/damaged';bad.mkdir();(bad/'manifest.xml').write_text('<invalid>')
 entries=run('backup-list').findall('backup');badkey=next(n.get('id') for n in entries if n.get('readable')=='false')
 run('backup-remove',key=badkey,overwrite='true');assert not bad.exists()
 (bundle/'unrelated.txt').write_text('keep')
 run('backup-remove',key=key,overwrite='true');assert not (bundle/'manifest.xml').exists() and (bundle/'unrelated.txt').read_text()=='keep'
print('Backup manager: categories, catalog, verification, transactional rollback, selective restore and invalid-backup deletion passed')
