"""Real TLS, downloader, browser, scanner and supervisor; original fixture content only."""
import os,sys,pathlib,tempfile,subprocess,shutil,json,hashlib,ssl,http.server,threading,time,io,zipfile,xml.etree.ElementTree as ET
launcher,worker,service,probe,tls=map(lambda p:pathlib.Path(p).resolve(),sys.argv[1:6])
with tempfile.TemporaryDirectory(prefix='rr-demo-catalog-ui-') as tmp:
 root=pathlib.Path(tmp).resolve();demos=root/'My DOS Demos';requests=[]
 content={'SECOND.EXE':b'Original nonexecuted executable fixture','REALITY.FC':b'Original support data','README.1ST':b'Original fixture permission notice'}
 def package(files):
  stream=io.BytesIO()
  with zipfile.ZipFile(stream,'w',zipfile.ZIP_STORED) as archive:
   for name,data in files.items():archive.writestr(name,data)
  return stream.getvalue()
 preview=(launcher.parent/'resources/themes/default/icons/menu/about.png').read_bytes()
 payload=package(content);slow=package(dict(content,**{'LARGE.DAT':b'x'*500000}))
 class Handler(http.server.BaseHTTPRequestHandler):
  def log_message(self,*args):pass
  def do_GET(self):
   requests.append(self.path);data=preview if self.path=='/preview.png' else b'Original nondecoded video fixture' if self.path=='/video.avi' else slow if self.path=='/slow.zip' else payload
   self.send_response(200);self.send_header('Content-Length',str(len(data)));self.end_headers()
   try:
    for at in range(0,len(data),2048):
     self.wfile.write(data[at:at+2048]);self.wfile.flush()
     if self.path=='/slow.zip':time.sleep(.03)
   except (BrokenPipeError,ConnectionResetError,ssl.SSLError):pass
 server=http.server.ThreadingHTTPServer(('127.0.0.1',0),Handler);cert=root/'cert';key=root/'key'
 subprocess.run(['openssl','req','-x509','-newkey','rsa:2048','-nodes','-days','1','-subj','/CN=localhost','-addext','subjectAltName=DNS:localhost','-keyout',str(key),'-out',str(cert)],check=True,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
 context=ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER);context.load_cert_chain(cert,key);server.socket=context.wrap_socket(server.socket,server_side=True);threading.Thread(target=server.serve_forever,daemon=True).start();url=f'https://localhost:{server.server_port}'
 entry=dict(id='fixture-demo',title='Original Demo',system='demoscene',description='Original local TLS fixture production.',developer='Fixture Crew',license='Unlicense',license_url=url+'/license',license_notice='Original test bytes only.',source_url=url+'/source',download_url=url+'/demo.zip',sha256=hashlib.sha256(payload).hexdigest(),archive_type='zip',install_mode='extract',launch_file='SECOND.EXE',version='1',download_bytes=len(payload),max_unpacked_bytes=10000,demo_cycles='26800',demo_sound_card='sbpro2',demo_cpu_core='dynamic',screenshot_url=url+'/preview.png',release_date='19930801000000')
 slowentry=dict(entry,id='slow-demo',title='Slow Demo',download_url=url+'/slow.zip',download_bytes=len(slow),max_unpacked_bytes=600000,sha256=hashlib.sha256(slow).hexdigest())
 resources=root/'resources';resources.mkdir();(resources/'themes').symlink_to(launcher.parent/'resources/themes',target_is_directory=True);(resources/'demoscene').mkdir();manifest=resources/'demoscene/catalog.json';catalog=dict(schema_version=1,catalog_version='original-fixture',games=[entry,slowentry]);manifest.write_text(json.dumps(catalog))
 binary=root/'retrorun-launcher'
 for src in [launcher,worker,service,launcher.parent/'retrorun-launcher-session']:shutil.copy2(src,root/src.name)
 core=root/'cores';core.mkdir();(core/'dosbox_pure_libretro.so').write_bytes(b'Unexecuted core fixture')
 captured=root/'launched.json';frontend=root/'frontend';frontend.write_text('#!/usr/bin/python3\nimport os,sys,json,pathlib\npathlib.Path('+repr(str(captured))+').write_text(json.dumps(sys.argv[1:]))\npathlib.Path(os.environ["RETRORUN_UI_SCRIPT"]).write_text('+repr('PAUSE 600\nSCREEN '+str(root/'resumed.bmp')+'\n')+')\n');frontend.chmod(0o700)
 settings=root/'launcher.xml';settings.write_text('<launcher><demoScenePath>'+str(demos)+'</demoScenePath><animationLevel>off</animationLevel><uiSounds>false</uiSounds></launcher>')
 config=root/'global.cfg';config.write_text('dosbox_pure_cycles = auto\n');original=config.read_bytes();systems=root/'systems.xml';systems.write_text('<systemList><system><name>dos</name><fullname>DOS</fullname><path>'+str(root/'roms/dos')+'</path><extension>.exe .zip</extension><retrorun><executable>'+str(frontend)+'</executable><core>other.so</core><config>'+str(config)+'</config><systemCores>'+str(core)+'</systemCores><userCores>'+str(root/'no-user-cores')+'</userCores></retrorun></system></systemList>')
 env=dict(os.environ,LD_PRELOAD=str(probe)+':'+str(tls),RETRORUN_TEST_TLS_CA=str(cert),SDL_VIDEODRIVER='dummy',SDL_RENDER_DRIVER='software',SDL_AUDIODRIVER='dummy',RETRORUN_UI_BEFORE_PRESENT=str(root/'live.bmp'),XDG_CACHE_HOME=str(root/'cache'))
 def ui(steps,name):
  script=root/(name+'.steps');script.write_text('\n'.join('SCREEN '+str(root/s[7:]) if s.startswith('SCREEN ') else s for s in steps)+'\n')
  run=subprocess.run([str(binary),str(systems),'--state',str(root/(name+'.state'))],env=dict(env,RETRORUN_UI_SCRIPT=str(script)),capture_output=True,text=True,timeout=35)
  assert run.returncode==0,(run.stdout,run.stderr)
  return run
 ui(['Left','Left','Up','Up','Return','PAUSE 1000','SCREEN empty-library.bmp','Return','PAUSE 1000','SCREEN available.bmp','Return','SCREEN details.bmp','Down','Down','Return','SCREEN license.bmp'],'browse');assert requests and all(path=='/preview.png' for path in requests),'Browsing must fetch only its small preview, never the demo video/package'
 assert (root/'empty-library.bmp').read_bytes()!=(root/'available.bmp').read_bytes(),'Catalog appeared before it was opened'
 before=len(requests);ui(['Left','Left','Up','Up','Return','PAUSE 500','Return','PAUSE 500','Return','Return','SCREEN destination.bmp','Escape'],'destination-cancel');assert len(requests)==before,'Choosing/cancelling a destination downloaded content'
 ui(['Left','Left','Up','Up','Return','PAUSE 500','Return','PAUSE 500','Return','Return','Return','PAUSE 800','SCREEN installed.bmp','Escape','Return'],'install')
 assert captured.exists(),'Installed demo did not launch';args=json.loads(captured.read_text());exe=pathlib.Path(args[-1]);assert exe.name=='SECOND.EXE' and demos in exe.parents,args
 for name,data in content.items():assert (exe.parent/name).read_bytes()==data,'Upstream package changed'
 assert 'dosbox_pure_cycles = 26800' in pathlib.Path(args[args.index('-c')+1]).read_text();assert 'dosbox_pure_cpu_core = dynamic' in pathlib.Path(args[args.index('-c')+1]).read_text();assert config.read_bytes()==original
 assert (exe.parent/'demo.xml').exists() and (exe.parent/'metadata.xml').exists() and (root/'resumed.bmp').exists()
 listed=subprocess.run([str(worker),'--operation','demoscene-list','--systems',str(systems),'--config',str(root)],capture_output=True,text=True,check=True);games=ET.fromstring(listed.stdout).findall('game');assert len(games)==1 and games[0].attrib['name']=='Original Demo',listed.stdout
 ui(['Left','Left','Up','Up','Return','PAUSE 500','f','Down','Down','Return','PAUSE 500','Down','Return','Return','Return','PAUSE 300','Escape','PAUSE 500','SCREEN cancelled.bmp'],'cancel')
 assert not list((demos/'Free Games').glob('.retrorun-free-stage.*')),'Cancelled stage was not cleaned'
 index=ET.parse(demos/'Free Games/.retrorun-free-games.xml');assert len(index.findall('game'))==1
 # Exercise checksum and space errors through the same real HTTPS worker.
 def request(op,identifier,extra=None):
  run=subprocess.run([str(service),'--operation',op,'--systems',str(systems),'--preferences',str(root),'--manifest',str(manifest),'--key',identifier],env=dict(env,**(extra or {})),capture_output=True,text=True,timeout=15)
  xml='\n'.join(line for line in run.stdout.splitlines() if not line.startswith('RETRORUN_PROGRESS ') and not line.startswith('RETRORUN_EVENT '))
  return run,ET.fromstring(xml)
 broken=dict(entry,id='checksum-demo',sha256='0'*64);catalog['games'].append(broken);manifest.write_text(json.dumps(catalog))
 run,out=request('demoscene-catalog-install','checksum-demo');assert run.returncode!=0 and 'checksum' in out.attrib.get('error','').lower(),run.stdout
 before=len(requests);run,out=request('demoscene-catalog-install','slow-demo',{'RETRORUN_TEST_NO_SPACE':'1'});assert run.returncode!=0 and 'storage' in out.attrib.get('error','').lower() and len(requests)==before,run.stdout
 # Read-only and space exhaustion are distinct and must not initiate HTTP.
 before=len(requests);run,out=request('demoscene-catalog-install','slow-demo',{'RETRORUN_TEST_READ_ONLY':'1'});assert run.returncode!=0 and 'read-only' in out.attrib.get('error','').lower() and 'full' not in out.attrib.get('error','').lower() and len(requests)==before,run.stdout
 run=subprocess.run([str(service),'--operation','demoscene-catalog-install','--systems',str(systems),'--preferences',str(root),'--manifest',str(manifest),'--key','slow-demo','--root',str(root/'unconfigured-target')],env=env,capture_output=True,text=True,timeout=15)
 assert run.returncode!=0 and 'Invalid demo download destination' in run.stdout and not (root/'unconfigured-target').exists(),run.stdout
 invalid=dict(entry,demo_cycles='0');manifest.write_text(json.dumps(dict(catalog,games=[invalid])));run,out=request('demoscene-catalog-list','');assert run.returncode!=0 and 'cycles' in out.attrib.get('error','').lower(),run.stdout
 manifest.write_text(json.dumps(catalog))
 video=b'Original nondecoded video fixture'
 ve=dict(entry,id='video-demo',title='Video Demo',download_url=url+'/video.avi',stream_url=url+'/video.avi',download_bytes=len(video),max_unpacked_bytes=len(video),sha256=hashlib.sha256(video).hexdigest(),archive_type='none',install_mode='direct',launch_file='movie.avi',media_type='video')
 for key in ['demo_cycles','demo_sound_card','demo_cpu_core']:ve.pop(key,None)
 catalog['games']=[ve];manifest.write_text(json.dumps(catalog))
 before=len(requests);run,out=request('demoscene-catalog-list','');assert run.returncode==0 and len(requests)==before and 'stream' not in out.find('game').attrib,run.stdout
 run,out=request('demoscene-catalog-install','video-demo');assert run.returncode==0,run.stdout
 installedVideo=pathlib.Path(out.find('game').attrib['path']);assert installedVideo.read_bytes()==video
 assert ET.parse(installedVideo.parent/'demo.xml').findtext('content')=='movie.avi'
 listed=subprocess.run([str(worker),'--operation','demoscene-list','--systems',str(systems),'--config',str(root)],capture_output=True,text=True,check=True);assert str(installedVideo) in listed.stdout and 'Video Demo' in listed.stdout,listed.stdout
 # Network permission does not hide catalog or installed items. Legacy stream fields never expose an online action.
 settings.write_text(settings.read_text().replace('</launcher>','<freeGamesNetwork>false</freeGamesNetwork></launcher>'))
 run,out=request('demoscene-catalog-list','');assert run.returncode==0 and 'stream' not in out.find('game').attrib and out.find('game').attrib['installed']=='true',run.stdout
 for patch in [dict(launch_file='bad.exe'),dict(media_type='other')]:
  manifest.write_text(json.dumps(dict(catalog,games=[dict(ve,**patch)])));run,out=request('demoscene-catalog-list','');assert run.returncode!=0,patch
 manifest.write_text(json.dumps(catalog))
 server.shutdown();ui(['Left','Left','Up','Up','Return','PAUSE 500','SCREEN offline.bmp'],'offline')
 if os.environ.get('RETRORUN_DEMOSCENE_PREVIEWS'):
  out=pathlib.Path(os.environ['RETRORUN_DEMOSCENE_PREVIEWS']);out.mkdir(parents=True,exist_ok=True)
  for image in root.glob('*.bmp'):shutil.copy2(image,out/('catalog-'+image.name))
print('Demo catalog offline browse, explicit HTTPS download, original files, sidecars, immediate scan/launch/return and cancellation passed')
