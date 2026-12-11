"""Real HTTPS worker + real SDL controller navigation; only original fixtures."""
import os,sys,tempfile,pathlib,subprocess,shutil,json,hashlib,ssl,http.server,threading,time,struct,zlib,xml.etree.ElementTree as ET
launcher,service,probe,tls_probe=map(lambda p:pathlib.Path(p).resolve(),sys.argv[1:5])
def png():
 def chunk(kind,data):return struct.pack('>I',len(data))+kind+data+struct.pack('>I',zlib.crc32(kind+data)&0xffffffff)
 return b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>IIBBBBB',8,8,8,3,0,0,0))+chunk(b'PLTE',bytes([30,120,180]))+chunk(b'IDAT',zlib.compress((b'\0'+bytes(8))*8))+chunk(b'IEND',b'')
with tempfile.TemporaryDirectory(prefix='rr-free-games-ui-') as tmp:
 root=pathlib.Path(tmp);payload=b'Original RetroRun Free Games fixture\n'*800;requests=[];catalog={}
 class Handler(http.server.BaseHTTPRequestHandler):
  def log_message(self,*a):pass
  def do_GET(self):
   requests.append(self.path)
   if self.path=='/catalog':data=json.dumps(catalog).encode()
   elif self.path=='/game.nes':data=payload
   elif self.path=='/image.png':data=png()
   elif self.path=='/slow.nes':data=payload*40
   else:self.send_error(404);return
   self.send_response(200);self.send_header('Content-Length',str(len(data)));self.end_headers()
   try:
    for at in range(0,len(data),4096):
     self.wfile.write(data[at:at+4096]);self.wfile.flush()
     if self.path=='/slow.nes':time.sleep(.05)
   except (BrokenPipeError,ConnectionResetError,ssl.SSLError):pass
 server=http.server.ThreadingHTTPServer(('127.0.0.1',0),Handler)
 cert=root/'cert.pem';key=root/'key.pem'
 subprocess.run(['openssl','req','-x509','-newkey','rsa:2048','-nodes','-days','1','-subj','/CN=localhost','-addext','subjectAltName=DNS:localhost','-keyout',str(key),'-out',str(cert)],check=True,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
 context=ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER);context.load_cert_chain(cert,key);server.socket=context.wrap_socket(server.socket,server_side=True);thread=threading.Thread(target=server.serve_forever,daemon=True);thread.start();url=f'https://localhost:{server.server_port}'
 entry=dict(id='own-homebrew',title='Own Homebrew',system='nes',description='An original local HTTPS test fixture.',genre='Test',developer='RetroRun tests',license='Unlicense',license_url=url+'/license',license_notice='Original test bytes, no third-party game assets.',source_url=url+'/source',download_url=url+'/game.nes',sha256=hashlib.sha256(payload).hexdigest(),archive_type='none',install_mode='direct',launch_file='own.nes',version='1',download_bytes=len(payload),max_unpacked_bytes=len(payload),screenshot_url=url+'/image.png',cover_width=140,cover_height=200)
 slow=dict(entry,id='slow-homebrew',title='Slow Homebrew',download_url=url+'/slow.nes',download_bytes=len(payload)*40,max_unpacked_bytes=len(payload)*40,sha256=hashlib.sha256(payload*40).hexdigest())
 catalog.update(schema_version=1,catalog_version='fixture-1',games=[entry,slow])
 resources=root/'resources';resources.mkdir();(resources/'themes').symlink_to(launcher.parent/'resources/themes',target_is_directory=True);(resources/'freegames').mkdir();(resources/'freegames/catalog.json').write_text(json.dumps(catalog))
 binary=root/'retrorun-launcher';shutil.copy2(launcher,binary);shutil.copy2(service,root/'retrorun-system-service');shutil.copy2(launcher.parent/'retrorun-launcher-session',root/'retrorun-launcher-session')
 roms=root/'roms/nes';roms.mkdir(parents=True);launched=root/'launched';script_game=root/'launch.sh';script_game.write_text('#!/bin/sh\nprintf "%s" "$1" > "'+str(launched)+'"\ncat > "$RETRORUN_UI_SCRIPT" <<\'RESUME_STEPS\'\nPAUSE 400\nEscape\nRight\nRight\nReturn\nPAUSE 400\nSCREEN '+str(root/'normal-library.bmp')+'\nRESUME_STEPS\n');script_game.chmod(0o700)
 systems=root/'systems.xml';systems.write_text('<systemList><system><name>nes</name><fullname>NES</fullname><path>'+str(roms)+'</path><extension>.nes</extension><command>'+str(script_game)+' %ROM%</command></system></systemList>')
 settings=root/'launcher.xml';settings.write_text('<launcher><animationLevel>off</animationLevel><uiSounds>false</uiSounds><sleepMinutes>0</sleepMinutes><freeGamesUrl>'+url+'/catalog</freeGamesUrl></launcher>')
 env=dict(os.environ,LD_PRELOAD=str(probe)+':'+str(tls_probe),RETRORUN_TEST_TLS_CA=str(cert),RETRORUN_UI_BEFORE_PRESENT=str(root/'live.bmp'),SDL_VIDEODRIVER='dummy',SDL_RENDER_DRIVER='software',SDL_AUDIODRIVER='dummy',XDG_CACHE_HOME=str(root/'cache'))
 def ui(commands,name):
  steps=root/(name+'.steps');steps.write_text('\n'.join('SCREEN '+str(root/c[7:]) if c.startswith('SCREEN ') else c for c in commands)+'\n');e=dict(env,RETRORUN_UI_SCRIPT=str(steps));result=subprocess.run([str(binary),str(systems)],env=e,capture_output=True,text=True,timeout=60);assert result.returncode==0,(name,result.stdout,result.stderr)
  if os.environ.get('RETRORUN_FREE_GAMES_PREVIEWS'):
   target=pathlib.Path(os.environ['RETRORUN_FREE_GAMES_PREVIEWS']);target.mkdir(parents=True,exist_ok=True)
   for image in root.glob('*.bmp'):shutil.copy2(image,target/image.name)
   (target/(name+'.log')).write_text(result.stdout+'\n'+result.stderr)
  return result
 # Enter Free Games through X-TRA, download explicitly, then launch via normal UI.
 first=ui(['Left','Left','Down','SCREEN tools-free-games.bmp','Return','PAUSE 600','SCREEN empty-library.bmp','Return','PAUSE 400','SCREEN catalog.bmp','Return','PAUSE 300','SCREEN details.bmp','Return','PAUSE 700','SCREEN installed.bmp','Escape','Escape','PAUSE 300','Escape','Right','Right','Return','PAUSE 400','SCREEN immediate-library.bmp','Escape','Left','Left','Down','Return','PAUSE 300','Return','PAUSE 300','Down','Return'],'install')
 assert '[nes] Found 1 games' not in first.stdout,'Catalog game leaked into the normal system library'
 def pixel(file,x,y):
  image=file.read_bytes();offset=struct.unpack_from('<I',image,10)[0];width,height=struct.unpack_from('<ii',image,18);bits=struct.unpack_from('<H',image,28)[0];stride=((width*bits+31)//32)*4;row=(height-1-y) if height>0 else y;start=offset+row*stride+x*(bits//8);return tuple(image[start:start+3][::-1])
 assert (root/'empty-library.bmp').read_bytes()!=(root/'catalog.bmp').read_bytes(),'Catalog appeared before it was opened'
 assert pixel(root/'catalog.bmp',440,30)==(195,0,25),'Catalog screenshot is not the Free Games page'
 assert pixel(root/'immediate-library.bmp',80,30)==(195,0,25),'Systems tab could not be reached after installation'
 assert pixel(root/'normal-library.bmp',80,30)==(195,0,25),'Normal library was not restored after the supervised game session'
 assert launched.exists(),'Installed game launch action did not invoke the configured command'
 installed=ET.parse(roms/'Free Games/.retrorun-free-games.xml').getroot();record=installed.find('game');assert record is not None and record.attrib['id']=='own-homebrew'
 gamepath=roms/record.attrib['file'];assert gamepath.read_bytes()==payload and launched.read_text()==str(gamepath)
 assert requests.count('/game.nes')==1,'Game download repeated without consent'
 assert record.attrib.get('image') and (gamepath.parent/'RETROrun-ARTWORK.image').read_bytes()==png(),'Downloaded artwork was not installed with the game'
 assert struct.unpack_from('>II',(roms/record.attrib['image']).read_bytes(),16)==(358,512),'NES cover shape is incorrect'
 assert record.findtext('description')==entry['description'] and record.attrib['developer']==entry['developer'],'Catalog metadata missing'
 assert ET.parse(settings).getroot().findtext('freeGamesUrl')==url+'/catalog'
 # Refresh writes a validated offline cache; later browsing must not contact it.
 args=[str(service),'--operation','freegames-refresh','--preferences',str(root),'--systems',str(systems),'--manifest',str(resources/'freegames/catalog.json')]
 result=subprocess.run(args,env=env,capture_output=True,text=True,timeout=20);assert result.returncode==0,result.stdout
 assert (root/'free-games/catalog.json').exists()
 # Fault injection is confined to the test preload; production uses statvfs.
 forced=[str(service),'--operation','freegames-install','--preferences',str(root),'--systems',str(systems),'--manifest',str(resources/'freegames/catalog.json'),'--key','own-homebrew','--overwrite','true']
 no_space=subprocess.run(forced,env=dict(env,RETRORUN_TEST_NO_SPACE='1'),capture_output=True,text=True,timeout=10)
 assert no_space.returncode!=0 and 'Not enough free storage' in no_space.stdout,no_space.stdout
 assert requests.count('/game.nes')==1 and gamepath.read_bytes()==payload,'ENOSPC downloaded or changed game data'
 # A slow transfer is cancellable through the controller; no partial game leaks.
 ui(['Left','Left','Down','Return','PAUSE 500','Down','Return','PAUSE 200','Return','PAUSE 300','Escape','PAUSE 300','SCREEN cancelled.bmp'],'cancel')
 index=ET.parse(roms/'Free Games/.retrorun-free-games.xml').getroot();assert len(index.findall('game'))==1,'Cancelled game was installed'
 assert not list((roms/'Free Games').glob('.retrorun-free-stage.*')),'Cancelled stage was not cleaned'
 # Stop the local server, keep the network permission off, and browse cached data.
 tree=ET.parse(settings);node=ET.SubElement(tree.getroot(),'freeGamesNetwork');node.text='false';tree.write(settings)
 server.shutdown();server.server_close();thread.join(timeout=3)
 before=list(requests)
 ui(['Left','Left','Down','Return','PAUSE 400','SCREEN offline.bmp','f','Return','PAUSE 300','f','Down','Return','SCREEN filters.bmp','Return','PAUSE 300'],'offline')
 assert requests==before,'Offline browsing accessed the network'
 assert (root/'offline.bmp').read_bytes()!=(root/'catalog.bmp').read_bytes(),'Installed/offline state did not change presentation'
 if os.environ.get('RETRORUN_FREE_GAMES_PREVIEWS'):
  target=pathlib.Path(os.environ['RETRORUN_FREE_GAMES_PREVIEWS']);target.mkdir(parents=True,exist_ok=True)
  for image in root.glob('*.bmp'):shutil.copy2(image,target/image.name)
print('Real SDL Free Games: HTTPS download, SHA256/install, direct launch, cancellation, offline cache and filtering passed')
