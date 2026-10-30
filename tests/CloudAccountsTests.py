"""Real bundled rclone, private Unix control API and local alias (no cloud secrets)."""
import os,pathlib,subprocess,sys,tempfile,xml.etree.ElementTree as ET,signal,select,time,ssl,http.server,threading,base64
service=pathlib.Path(sys.argv[1]).resolve();rclone=pathlib.Path(sys.argv[2]).resolve()
with tempfile.TemporaryDirectory(prefix='rr-cloud-accounts-') as temporary:
 root=pathlib.Path(temporary);games=root/'games';settings=root/'config/launcher';config=root/'config/rclone/rclone.conf';cloud=root/'cloud'
 for p in (games/'saves',settings,config.parent,cloud):p.mkdir(parents=True)
 config.write_text('[existing vault]\ntype = alias\nremote = '+str(cloud)+'\n');config.chmod(0o600)
 original=config.read_bytes();(games/'saves/game.srm').write_bytes(b'fixture')
 env=dict(os.environ,RETRORUN_RCLONE_EXECUTABLE=str(rclone))
 def args(operation,**kw):
  a=[str(service),'--operation',operation]
  for k,v in dict(root=games,preferences=settings,config=config,**kw).items():a+=['--'+k.replace('_','-'),str(v)]
  return a
 def run(operation,ok=True,secret="",**kw):
  p=subprocess.run(args(operation,**kw),env=env,input=secret+"\n",capture_output=True,text=True,timeout=45)
  assert p.stdout,(operation,p.returncode,p.stderr)
  node=ET.fromstring('\n'.join(x for x in p.stdout.splitlines() if not x.startswith('RETRORUN_')))
  assert (p.returncode==0)==ok,(operation,p.stdout,p.stderr);return node
 accounts=run('cloud-accounts');account=accounts.find('account');key=account.get('id');assert key and len(key)==64
 assert account.get('name')!='existing vault' and {p.get('id') for p in accounts.findall('provider')}=={'drive','dropbox','onedrive','webdav','sftp'}
 run('cloud-rename',key=key,value='My backup account');assert config.read_bytes()==original
 assert run('cloud-accounts').find('account').get('name')=='My backup account'
 run('cloud-test',key=key);assert run('cloud-accounts').find('account').get('connected')=='true'
 created=run('backup-create',value='saves').find('backup');backup=created.get('id')
 run('backup-send',key=backup,service=key,overwrite='true')
 remote=run('backup-list-cloud',service=key).find('backup');assert remote is not None and remote.get('location')=='My backup account'
 checked=run('backup-check',key=remote.get('id'),service=key,value='cloud');assert checked.get('valid')=='true'
 # Remote deletion should work even if one of its payload files disappeared.
 payload=next(cloud.rglob('game.srm'));payload.unlink()
 run('backup-remove',key=remote.get('id'),service=key,value='cloud',overwrite='true');assert not list(cloud.rglob('manifest.xml'))
 # Real HTTPS WebDAV setup uses rclone's password obscuring and authenticates
 # against a local TLS fixture, rather than assuming config/create means connected.
 certificate=root/'certificate.pem';private=root/'fixture-key.pem'
 generated=subprocess.run(['openssl','req','-x509','-newkey','rsa:2048','-nodes','-days','1','-subj','/CN=127.0.0.1','-addext','subjectAltName=IP:127.0.0.1','-keyout',str(private),'-out',str(certificate)],capture_output=True,timeout=10)
 assert generated.returncode==0,'Cannot generate TLS fixture'
 class Dav(http.server.BaseHTTPRequestHandler):
  requests=0
  def log_message(self,*args):pass
  def do_PROPFIND(self):
   expected='Basic '+base64.b64encode(b'fixture:SYNTHETIC_PASSWORD').decode()
   if self.headers.get('Authorization')!=expected:self.send_response(401);self.send_header('WWW-Authenticate','Basic realm="fixture"');self.end_headers();return
   Dav.requests+=1
   body=b'<?xml version="1.0"?><d:multistatus xmlns:d="DAV:"><d:response><d:href>/dav/</d:href><d:propstat><d:prop><d:resourcetype><d:collection/></d:resourcetype><d:getcontentlength>0</d:getcontentlength><d:getlastmodified>Wed, 28 Oct 2026 12:00:00 GMT</d:getlastmodified></d:prop><d:status>HTTP/1.1 200 OK</d:status></d:propstat></d:response></d:multistatus>'
   self.send_response(207);self.send_header('Content-Type','application/xml');self.send_header('Content-Length',str(len(body)));self.end_headers();self.wfile.write(body)
 server=http.server.HTTPServer(('127.0.0.1',0),Dav);tls=ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER);tls.load_cert_chain(certificate,private);server.socket=tls.wrap_socket(server.socket,server_side=True)
 thread=threading.Thread(target=server.serve_forever,daemon=True);thread.start();env['SSL_CERT_FILE']=str(certificate)
 try:
  form='<account provider="webdav" name="DAV fixture" address="https://127.0.0.1:'+str(server.server_port)+'/dav/" username="fixture" password="SYNTHETIC_PASSWORD"/>'
  run('cloud-add',secret=form);assert Dav.requests>0,'Account was not actually tested'
  dav=next(a for a in run('cloud-accounts').findall('account') if a.get('name')=='DAV fixture')
  assert 'SYNTHETIC_PASSWORD' not in config.read_text() and '[existing vault]' in config.read_text()
  run('cloud-disconnect',key=dav.get('id'),overwrite='true')
 finally:server.shutdown();thread.join(timeout=2);server.server_close();env.pop('SSL_CERT_FILE',None)
 # Each browser provider reaches the documented localhost authorization flow;
 # cancelling never commits a half-configured account to the real config.
 for provider in ('drive','dropbox','onedrive'):
  before=config.read_bytes();process=subprocess.Popen(args('cloud-add'),env=env,stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=subprocess.PIPE,start_new_session=True)
  process.stdin.write(('<account provider="'+provider+'" name="Test account"/>\n').encode());process.stdin.flush()
  deadline=time.monotonic()+20;found=False
  while time.monotonic()<deadline:
   if not select.select([process.stdout],[],[],.2)[0]:continue
   line=process.stdout.readline().decode()
   if not line:break
   if line.startswith('RETRORUN_EVENT '):
    event=ET.fromstring(line[15:]);
    if event.get('stage')=='browser':assert event.get('url')=='http://127.0.0.1:53683' and '-L 53682:' in event.get('command');found=True;break
  os.killpg(process.pid,signal.SIGKILL);process.communicate(timeout=5)
  assert found,provider+' did not reach browser authorization'
  assert config.read_bytes()==before,'cancelled account replaced existing config'
 # SFTP presents the real loopback SSH host fingerprints before any login.
 if pathlib.Path('/usr/bin/ssh-keyscan').exists():
  before=config.read_bytes();process=subprocess.Popen(args('cloud-add'),env=env,stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=subprocess.PIPE,start_new_session=True)
  process.stdin.write(b'<account provider="sftp" name="SSH fixture" host="127.0.0.1" port="22" username="fixture" password="SYNTHETIC_PASSWORD"/>\n');process.stdin.flush()
  found=False;deadline=time.monotonic()+20
  while time.monotonic()<deadline:
   if not select.select([process.stdout],[],[],.2)[0]:continue
   line=process.stdout.readline().decode()
   if not line:break
   if line.startswith('RETRORUN_EVENT ') and ET.fromstring(line[15:]).get('stage')=='trust':found=True;break
  if found:
   process.stdin.write(b'<answer value="false"/>\n');process.stdin.flush();stdout,stderr=process.communicate(timeout=5)
   assert process.returncode!=0 and config.read_bytes()==before
   assert b'SYNTHETIC_PASSWORD' not in stdout+stderr
  else:
   os.killpg(process.pid,signal.SIGKILL);process.communicate(timeout=5)
   raise AssertionError('SFTP did not ask to verify the server identity')
 run('cloud-disconnect',key=key,overwrite='true');assert not run('cloud-accounts').findall('account')
 assert (config.stat().st_mode&0o777)==0o600
 logs=root/'logs/backup.log';assert logs.exists()
 text=logs.read_text();assert 'SYNTHETIC_PASSWORD' not in text and 'access_token' not in text and 'refresh_token' not in text and 'auth?state=' not in text
print('Cloud accounts: existing-config import, private API, friendly rename, test, catalog/upload/verify/delete, OAuth start/cancel and config preservation passed')
