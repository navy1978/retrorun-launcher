"""Synthetic playlists only; no public stream or content download."""
import pathlib,sys,tempfile,subprocess,os,xml.etree.ElementTree as ET,threading,http.server
service=sys.argv[1]
with tempfile.TemporaryDirectory(prefix='rr-media-store-') as tmp:
 root=pathlib.Path(tmp);games=root/'games';games.mkdir();imports=games/'media';imports.mkdir();preferences=root/'config/launcher.xml';preferences.parent.mkdir()
 def call(op,extra=(),source='',ok=True):
  p=subprocess.run([service,'--operation',op,'--preferences',str(preferences),'--root',str(games),*extra],input=source+'\n',text=True,capture_output=True,timeout=15)
  payload="\n".join(line for line in p.stdout.splitlines() if not line.startswith("RETRORUN_PROGRESS "));r=ET.fromstring(payload);assert ('error' not in r.attrib)==ok,(p.stdout,p.stderr);return r,p
 playlist=imports/'Fixture.m3u';playlist.write_text('#EXTM3U\n#EXTINF:-1 group-title="Group",First\nclip.mp4\n')
 r,_=call('media-list');assert r.find('import').get('name')=='Fixture.m3u'
 call('media-import',['--filename','Fixture.m3u']);r,_=call('media-list');key=r.find('playlist').get('id')
 r,_=call('media-open',['--identifier',key]);assert r.get('entries')=='1';catalog=pathlib.Path(r.get('catalog'));assert catalog.is_relative_to(imports) if hasattr(catalog,'is_relative_to') else str(catalog).startswith(str(imports));cache=catalog.parent;old=catalog.read_bytes();assert str(imports/'clip.mp4').encode() in old
 playlist.write_text('#EXTM3U\n#EXTINF:-1,Changed\nother.mp4\n')
 call('media-open',['--identifier',key]);assert catalog.read_bytes()==old,'open must use cache'
 call('media-refresh',['--identifier',key]);assert catalog.read_bytes()!=old
 old=catalog.read_bytes();playlist.write_text('');call('media-refresh',['--identifier',key],ok=False);assert catalog.read_bytes()==old
 call('media-import',['--filename','../Fixture.m3u'],ok=False)
 (imports/'symlink.m3u').symlink_to(playlist);call('media-import',['--filename','symlink.m3u'],ok=False)
 call('media-add',source='ftp://example.test/list',ok=False)
 requests=[];download_paths=[]
 class Handler(http.server.BaseHTTPRequestHandler):
  tooLarge=False
  def log_message(self,*a):pass
  def do_GET(self):
   requests.append(self.path);download_paths.extend(imports.glob('.retrorun-cache/*/.source-*/playlist.part'))
   if self.tooLarge:self.send_response(200);self.send_header('Content-Length',str(128*1024*1024+1));self.end_headers();return
   body=b'#EXTM3U\n#EXTINF:-1,Remote\nchannel/stream.m3u8\n';self.send_response(200);self.end_headers();self.wfile.write(body)
 server=http.server.HTTPServer(('127.0.0.1',0),Handler);thread=threading.Thread(target=server.serve_forever,daemon=True);thread.start()
 source=f'http://127.0.0.1:{server.server_port}/lists/main.m3u?token=synthetic'
 (imports/'Remote.url').write_text(source+'\n');r,p=call('media-import',['--filename','Remote.url']);assert 'synthetic' not in p.stdout+p.stderr
 r,_=call('media-list');remote=next(p.get('id') for p in r.findall('playlist') if p.get('name')=='Remote');r,_=call('media-open',['--identifier',remote]);assert b'/lists/channel/stream.m3u8' in pathlib.Path(r.get('catalog')).read_bytes()
 call('media-open',['--identifier',remote]);assert len(requests)==1
 call('media-refresh',['--identifier',remote]);assert len(requests)==2
 # Old system-partition catalogs remain usable, and move only after success.
 legacy=preferences.parent/'media'/f'{remote}.catalog';current=next(imports.glob(f'.retrorun-cache/*/{remote}.catalog'));current.replace(legacy)
 r,_=call('media-open',['--identifier',remote]);assert pathlib.Path(r.get('catalog'))==legacy
 old_catalog=legacy.read_bytes();Handler.tooLarge=True
 r,_=call('media-refresh',['--identifier',remote],ok=False);assert '128 MiB download limit' in r.get('error') and legacy.read_bytes()==old_catalog
 Handler.tooLarge=False
 stale=cache/'.source-interrupted';stale.mkdir();(stale/'.owner').write_text('RetroRun playlist staging v1\n');(stale/'playlist.part').write_text('partial synthetic data')
 unrelated=cache/'.source-unrelated';unrelated.mkdir();(unrelated/'keep.txt').write_text('user data')
 call('media-refresh',['--identifier',remote]);assert not legacy.exists() and current.exists() and not stale.exists() and (unrelated/'keep.txt').read_text()=='user data'
 assert download_paths and all(str(p).startswith(str(imports)) for p in download_paths)
 assert not list(imports.glob('.retrorun-cache/*/.source-*/playlist.part'))
 assert not list((preferences.parent/'media').glob('.source-*'))
 server.shutdown();thread.join()
 settings=preferences.parent/'media/playlists.xml';assert settings.stat().st_mode & 0o077==0
 original_url=(imports/'Remote.url').read_bytes();cached=next(imports.glob(f'.retrorun-cache/*/{remote}.catalog'));old_cache=cached.read_bytes()
 call('media-rename',['--identifier',remote,'--value','  Televisione preferita  ']);r,_=call('media-list');assert next(p.get('name') for p in r.findall('playlist') if p.get('id')==remote)=='Televisione preferita'
 assert cached.read_bytes()==old_cache and (imports/'Remote.url').read_bytes()==original_url and len(requests)==4,'rename changed source/cache or used network'
 call('media-rename',['--identifier',remote,'--value','   '],ok=False);call('media-rename',['--identifier',remote,'--value','bad\nname'],ok=False)
 call('media-remove',['--identifier',remote]);assert (imports/'Remote.url').read_bytes()==original_url and not cached.exists();call('media-open',['--identifier',remote],ok=False)
 # Ten thousand entries survive persistence/catalog without API XML expansion.
 large=imports/'Large.m3u';large.write_text('#EXTM3U\n'+''.join(f'#EXTINF:-1,Entry {i}\nhttp://example.test/{i}\n' for i in range(10000)))
 call('media-import',['--filename','Large.m3u']);r,_=call('media-list');largekey=next(p.get('id') for p in r.findall('playlist') if p.get('name')=='Large');r,_=call('media-open',['--identifier',largekey]);assert r.get('entries')=='10000'
 # Source exceeds the original 16 MiB/100k limits; parse from disk, not a giant string.
 big=imports/'Big.m3u'
 with big.open('w') as output:
  output.write('#EXTM3U\n')
  for i in range(100005):output.write('#EXTINF:-1 tvg-logo="'+'x'*250+'" group-title="Test",Entry '+str(i)+'\nhttp://example.test/'+str(i)+'\n')
 assert big.stat().st_size>16*1024*1024
 call('media-import',['--filename','Big.m3u']);r,_=call('media-list');bigkey=next(p.get('id') for p in r.findall('playlist') if p.get('name')=='Big');r,_=call('media-open',['--identifier',bigkey]);assert r.get('entries')=='100005'
 assert not list((preferences.parent/'media').glob('.source-*.part'))
print('Media import, local/URL cache, refresh/failure preservation, relative URLs, private config and 10k catalog passed')
