"""Synthetic local bundle/restore integration; no game assets or host files."""
import hashlib, os, subprocess, sys, tempfile, ssl, http.server, threading, functools, xml.etree.ElementTree as ET
from pathlib import Path
service=Path(sys.argv[1]);request_env=dict(os.environ)
def request(operation,ok=True,**arguments):
    args=[str(service),'--operation',operation]
    for key,value in arguments.items():args+=['--'+key.replace('_','-'),str(value)]
    result=subprocess.run(args,env=request_env,capture_output=True,text=True,timeout=15)
    root=ET.fromstring(result.stdout)
    assert (result.returncode==0)==ok,(result.stdout,result.stderr)
    if not ok:assert root.get('error'),result.stdout
    return root
with tempfile.TemporaryDirectory(prefix='rr-backup-test-') as tmp:
    root=Path(tmp);source=root/'source';dest=root/'backups';restore=root/'restore'
    for path in [source,dest,restore]:path.mkdir()
    (source/'empty').mkdir();(source/'saves').mkdir();(source/'saves'/'Game.srm').write_bytes(b'user save fixture')
    (source/'settings.cfg').write_text('owner fixture')
    args=dict(root=source,target_root=dest,path='',destination='test-backup')
    out=request('backup-export',**args);assert out.get('count')=='4'
    bundle=dest/'test-backup';manifest=bundle/'manifest.xml'
    metadata=ET.parse(manifest).getroot()
    assert metadata.tag=='retroRunBackup' and metadata.get('version')=='1'
    for file in metadata:
        if file.tag=="directory":continue
        data=(bundle/'files'/file.get('path')).read_bytes()
        assert file.get('sha256')==hashlib.sha256(data).hexdigest()
    out=request('backup-inspect',manifest=manifest);assert out.get('count')=='4'
    request('backup-export',ok=False,**args) # Never silently replace an existing bundle.
    request('backup-restore',manifest=manifest,target_root=restore,path='saves',overwrite='false')
    assert (restore/'saves/Game.srm').read_bytes()==b'user save fixture'
    assert not (restore/'settings.cfg').exists()
    (restore/'settings.cfg').write_text('preserved')
    request('backup-restore',ok=False,manifest=manifest,target_root=restore,path='',overwrite='false')
    assert (restore/'settings.cfg').read_text()=='preserved'
    (bundle/'files/settings.cfg').write_text('corrupt')
    request('backup-restore',ok=False,manifest=manifest,target_root=restore,path='',overwrite='true')
    assert (restore/'settings.cfg').read_text()=='preserved' # Validate all before publishing any.
    assert (restore/'saves/Game.srm').read_bytes()==b'user save fixture'
    (bundle/'files/settings.cfg').write_text('owner fixture')
    request('backup-restore',manifest=manifest,target_root=restore,path='',overwrite='true')
    assert (restore/'settings.cfg').read_text()=='owner fixture'
    assert (restore/'empty').is_dir()
    (source/'link').symlink_to(source/'settings.cfg')
    request('backup-export',ok=False,root=source,target_root=dest,path='',destination='bad-links')
    assert not (dest/'bad-links').exists()
    (source/'link').unlink()
    request('backup-export',root=source,target_root=source,path='',destination='same-root')
    same=ET.parse(source/'same-root/manifest.xml').getroot()
    assert len(same)==4 and all('.retrorun-' not in item.get('path') and not item.get('path').startswith('same-root') for item in same)
    assert (source/'same-root/files/settings.cfg').read_text()=='owner fixture'
    request('backup-export',ok=False,root=source,target_root=source,path='',destination='same-root')
    (restore/'saves/Game.srm').unlink();(restore/'saves/Game.srm').symlink_to(source/'settings.cfg')
    request('backup-restore',ok=False,manifest=manifest,target_root=restore,path='saves',overwrite='true')
    assert (source/'settings.cfg').read_text()=='owner fixture'
    attack=root/'attack.xml';attack.write_text('<retroRunBackup version="1"><file path="../escape" bytes="0" sha256="'+'0'*64+'"/></retroRunBackup>')
    request('backup-inspect',ok=False,manifest=attack)
    request('backup-inspect',ok=False,manifest='http://example.invalid/manifest.xml')
    request('backup-inspect',ok=False,manifest='https://name:password@example.invalid/manifest.xml')
    # Interrupted hidden staging is not a valid bundle and is cleaned on next request.
    stage=restore/'.retrorun-backup-stage';stage.mkdir();(stage/'partial').write_bytes(b'partial')
    request('backup-restore',manifest=manifest,target_root=restore,path='settings.cfg',overwrite='true')
    assert not stage.exists()
    out=request('backup-inspect',manifest=manifest);fingerprint=out.get('manifestHash');assert len(fingerprint)==64
    request('backup-restore',ok=False,manifest=manifest,target_root=restore,path='settings.cfg',overwrite='true',key='0'*64)
    request('backup-restore',manifest=manifest,target_root=restore,path='settings.cfg',overwrite='true',key=fingerprint)
    # Real TLS fixture, using an ephemeral test CA. No external service or secrets.
    subprocess.run(['openssl','req','-x509','-newkey','rsa:2048','-nodes','-days','1','-subj','/CN=localhost','-addext','subjectAltName=DNS:localhost','-keyout',str(root/'key.pem'),'-out',str(root/'cert.pem')],check=True,capture_output=True)
    calls=[];served=threading.Event();release=threading.Event()
    class Quiet(http.server.SimpleHTTPRequestHandler):
        def log_message(self,*args):pass
        def do_GET(self):
            calls.append(self.path)
            if self.path=='/slow.bin':
                self.send_response(200);self.send_header('Content-Length','131072');self.end_headers()
                try:self.wfile.write(b'partial');self.wfile.flush();served.set();release.wait(5)
                except (BrokenPipeError,ConnectionError,ssl.SSLError):pass
            else:super().do_GET()
    server=http.server.ThreadingHTTPServer(('127.0.0.1',0),functools.partial(Quiet,directory=str(root)))
    context=ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER);context.load_cert_chain(root/'cert.pem',root/'key.pem')
    server.socket=context.wrap_socket(server.socket,server_side=True);threading.Thread(target=server.serve_forever,daemon=True).start()
    request_env.update(SSL_CERT_FILE=str(root/'cert.pem'),NO_PROXY='localhost,127.0.0.1')
    try:
        content=b'owned remote backup';(root/'remote.bin').write_bytes(content)
        base='https://localhost:'+str(server.server_port)
        remote=root/'remote.xml'
        def remote_manifest(checksum):
            doc=ET.Element('retroRunBackup',version='1');ET.SubElement(doc,'file',path='remote/state.srm',bytes=str(len(content)),sha256=checksum,url=base+'/remote.bin');ET.ElementTree(doc).write(remote)
        remote_manifest(hashlib.sha256(content).hexdigest())
        inspected=request('backup-inspect',manifest=base+'/remote.xml')
        assert calls==['/remote.xml'],calls # Inspection cannot download payloads.
        request('backup-restore',manifest=base+'/remote.xml',target_root=restore,path='remote',overwrite='false',key=inspected.get('manifestHash'))
        assert (restore/'remote/state.srm').read_bytes()==content
        remote_manifest('0'*64)
        request('backup-restore',ok=False,manifest=base+'/remote.xml',target_root=restore,path='remote',overwrite='true')
        assert (restore/'remote/state.srm').read_bytes()==content
        request('backup-inspect',ok=False,manifest=base+'/missing.xml')
        doc=ET.Element('retroRunBackup',version='1');ET.SubElement(doc,'file',path='remote/state.srm',bytes='131072',sha256='0'*64,url=base+'/slow.bin');ET.ElementTree(doc).write(remote)
        job=subprocess.Popen([str(service),'--operation','backup-restore','--manifest',base+'/remote.xml','--target-root',str(restore),'--path','remote','--overwrite','true'],env=request_env,stdout=subprocess.PIPE,stderr=subprocess.PIPE)
        try:
            assert served.wait(5),'Download did not start'
            job.kill();job.communicate(timeout=5)
            assert (restore/'remote/state.srm').read_bytes()==content,'Cancelled download replaced existing data'
        finally:
            release.set()
            if job.poll() is None:job.kill();job.communicate()
        request('backup-restore',manifest=manifest,target_root=restore,path='settings.cfg',overwrite='true')
        assert not (restore/'.retrorun-backup-stage').exists()
    finally:release.set();server.shutdown();server.server_close()
    if sys.platform.startswith('linux') and Path('/usr/bin/time').is_file():
        large=root/'large-source';large.mkdir();(large/'owned-data.bin').touch()
        with (large/'owned-data.bin').open('r+b') as file:file.truncate(64*1024*1024)
        memory=root/'rss.txt'
        job=subprocess.run(['/usr/bin/time','-f','%M','-o',str(memory),str(service),'--operation','backup-export','--root',str(large),'--path','','--target-root',str(dest),'--destination','large-fixture'],env=request_env,capture_output=True,text=True,timeout=20)
        assert job.returncode==0,(job.stdout,job.stderr)
        rss=int(memory.read_text().strip());assert rss<48*1024,('Backup buffered file in RAM',rss)
        assert (dest/'large-fixture/files/owned-data.bin').stat().st_size==64*1024*1024
        print('64 MiB backup peak RSS:',rss,'KiB')
print('Backup: real HTTPS/cancellation/manifest pinning, streaming SHA256 bundles, local/subtree/file restore, explicit overwrites, corrupt data, symlinks, traversal and interrupted staging passed')
