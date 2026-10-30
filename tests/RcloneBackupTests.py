"""Remote bundle round trip, confinement and failure tests with no cloud account.
Pass an optional real rclone executable to exercise its local alias backend.
"""
import hashlib,json,os,pathlib,subprocess,sys,tempfile,xml.etree.ElementTree as ET
service=pathlib.Path(sys.argv[1]).resolve()
real=pathlib.Path(sys.argv[2]).resolve() if len(sys.argv)>2 else None
with tempfile.TemporaryDirectory(prefix='rr-rclone-test-') as temporary:
 root=pathlib.Path(temporary)
 for name in ('source','backups','cloud','games','restore'):(root/name).mkdir()
 (root/'source/save.state').write_bytes(b'state fixture')
 (root/'source/empty').mkdir()
 config=root/'rclone.conf';config.write_text('[vault]\ntype = alias\nremote = '+str(root/'cloud')+'\n');config.chmod(0o600)
 fake=root/'rclone'
 fake.write_text((pathlib.Path(__file__).with_name('FakeRclone.py')).read_text())
 fake.chmod(0o700)
 env=dict(os.environ,RETRORUN_RCLONE_EXECUTABLE=str(real or fake),RR_ARGV_LOG=str(root/'argv.log'))
 def request(operation,ok=True,**arguments):
  args=[str(service),'--operation',operation]
  for key,value in arguments.items():args+=['--'+key.replace('_','-'),str(value)]
  response=subprocess.run(args,env=env,capture_output=True,text=True,timeout=20)
  assert 'DO_NOT_LEAK_THIS' not in response.stdout+response.stderr
  lines=response.stdout.splitlines();progress=[line for line in lines if line.startswith('RETRORUN_PROGRESS ')]
  reply=ET.fromstring('\n'.join(line for line in lines if not line.startswith('RETRORUN_')))
  assert (response.returncode==0)==ok,(operation,response.stdout,response.stderr)
  if not ok:assert reply.get('error')
  return reply,progress
 request('backup-export',root=root/'source',target_root=root/'backups',destination='bundle')
 meta=root/'backups/bundle/manifest.xml'
 out,_=request('backup-remotes',config=config);assert [x.get('name') for x in out.findall('remote')]==['vault']
 remote=dict(config=config,service='vault',path='archive/bundle')
 _,progress=request('backup-upload',manifest=meta,**remote);assert progress
 assert (root/'cloud/archive/bundle/manifest.xml').is_file()
 request('backup-upload',manifest=meta,**remote) # Identical retry must be safe.
 out,progress=request('backup-fetch',target_root=root/'games',**remote);assert progress
 cached=pathlib.Path(out.get('manifest'));assert os.path.commonpath([str(cached),str(root/'games/backups')])==str(root/'games/backups')
 inspected,_=request('backup-inspect',manifest=cached)
 request('backup-restore',manifest=cached,key=inspected.get('manifestHash'),target_root=root/'restore',overwrite='false')
 assert (root/'restore/save.state').read_bytes()==b'state fixture'
 assert (root/'restore/empty').is_dir()
 # Remote damage cannot become a published cache or change restored data.
 original=(root/'cloud/archive/bundle/files/save.state').read_bytes()
 (root/'cloud/archive/bundle/files/save.state').write_bytes(b'x'*len(original))
 before=set((root/'games/backups').iterdir())
 request('backup-fetch',ok=False,target_root=root/'games',**remote)
 assert set((root/'games/backups').iterdir())==before
 assert (root/'restore/save.state').read_bytes()==original
 (root/'cloud/archive/bundle/files/save.state').write_bytes(original)
 for path in ('../escape',':local:/escape','folder/../../escape','/absolute'):
  request('backup-fetch',ok=False,config=config,service='vault',path=path,target_root=root/'games')
 for name in ('--config','vault:','not-configured','$(touch nope)'):
  request('backup-fetch',ok=False,config=config,service=name,path='archive/bundle',target_root=root/'games')
 # Manifest traversal rejected before materializing external filenames.
 cloudmeta=root/'cloud/archive/bundle/manifest.xml';saved=cloudmeta.read_bytes()
 doc=ET.fromstring(saved);doc.find('file').set('path','../outside');cloudmeta.write_bytes(ET.tostring(doc))
 request('backup-fetch',ok=False,target_root=root/'games',**remote)
 assert not (root/'outside').exists();cloudmeta.write_bytes(saved)
 config.chmod(0o644);request('backup-remotes',ok=False,config=config);config.chmod(0o600)
 if not real:
  env['RR_FAIL']='1';request('backup-remotes',ok=False,config=config);env.pop('RR_FAIL')
  records=[json.loads(x) for x in (root/'argv.log').read_text().splitlines()]
  assert all(x[0]=='--config' for x in records)
  assert all('--' in x for x in records if 'copyto' in x or 'cat' in x)
print('rclone backup: remote selection, validated round trip, immutable retry, corruption, traversal, private config and sanitized failures passed')
