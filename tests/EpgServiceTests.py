"""Synthetic local/HTTP XMLTV only; preserve valid cache on every failed refresh."""
import datetime,gzip,http.server,os,pathlib,subprocess,sys,tempfile,threading,xml.etree.ElementTree as ET
service=sys.argv[1]
with tempfile.TemporaryDirectory(prefix='rr-epg-service-') as temporary:
 root=pathlib.Path(temporary);games=root/'games';(games/'media').mkdir(parents=True);config=root/'config';config.mkdir();prefs=config/'launcher.xml'
 def call(operation,extra=(),source='',ok=True):
  p=subprocess.run([service,'--operation',operation,'--root',str(games),'--preferences',str(prefs),*extra],input=source+'\n',text=True,capture_output=True,timeout=20)
  result=ET.fromstring('\n'.join(line for line in p.stdout.splitlines() if not line.startswith('RETRORUN_PROGRESS ')))
  assert (not result.get('error'))==ok,(p.stdout,p.stderr);return result,p
 playlist=games/'media/Test.m3u';playlist.write_text('#EXTM3U\n#EXTINF:-1 tvg-id="fixture-id" tvg-name="Fixture Channel",Channel\nhttps://example.invalid/live\n')
 call('media-import',['--filename','Test.m3u']);result,_=call('media-list');key=result.find('playlist').get('id');args=['--identifier',key]
 result,_=call('media-epg-status',args);assert result.get('enabled')=='false' and result.get('configured')=='false'
 now=datetime.datetime.now(datetime.timezone.utc);stamp=lambda delta:(now+datetime.timedelta(hours=delta)).strftime('%Y%m%d%H%M%S +0000')
 xml=f'<tv><channel id="fixture-id"><display-name>Fixture Channel</display-name></channel><programme channel="fixture-id" start="{stamp(-1)}" stop="{stamp(1)}"><title>Current fixture</title><desc>Useful description</desc></programme><programme channel="fixture-id" start="{stamp(1)}" stop="{stamp(2)}"><title>Next fixture</title></programme></tv>'
 guide=root/'guide.xml.gz';guide.write_bytes(gzip.compress(xml.encode()));call('media-epg-source',args,str(guide));result,_=call('media-epg-refresh',args);cached=pathlib.Path(result.get('cache'));old=cached.read_bytes();assert str(cached).startswith(str(games)) and result.get('refreshRequired')=='false'
 # Legacy cache migration stays offline and preserves refresh age.
 legacy=ET.parse(cached);legacy.getroot().set('version','1')
 for binding in list(legacy.getroot().findall('binding')):legacy.getroot().remove(binding)
 legacy.write(cached);os.utime(cached,(1000000000,1000000000))
 result,_=call('media-epg-status',args);upgraded=ET.parse(cached).getroot()
 assert upgraded.get('version')=='2' and upgraded.find('binding') is not None
 assert int(cached.stat().st_mtime)==1000000000,'Binding migration reset refresh age'
 assert int(result.get('updated'))==int(upgraded.get('updated')) and int(result.get('updated'))!=1000000000,'Status must use the download timestamp stored in the guide'
 old=cached.read_bytes()
 call('media-open',args);assert cached.read_bytes()==old
 guide.write_bytes(gzip.compress(xml.replace(stamp(-1),stamp(-3)).replace(stamp(1),stamp(-2)).replace(stamp(2),stamp(-1)).encode()));call('media-epg-refresh',args,ok=False);assert cached.read_bytes()==old,'Expired download replaced usable cache'
 guide.write_bytes(b'not XML');call('media-epg-refresh',args,ok=False);assert cached.read_bytes()==old
 call('media-epg-enable',[*args,'--value','false']);call('media-epg-refresh',args,ok=False);call('media-open',args)
 call('media-epg-enable',[*args,'--value','true']);requests=[]
 class Handler(http.server.BaseHTTPRequestHandler):
  fail=False
  def log_message(self,*a):pass
  def do_GET(self):
   requests.append(self.path)
   if self.fail:self.send_response(503);self.end_headers();return
   body=gzip.compress(xml.encode());self.send_response(200);self.end_headers();self.wfile.write(body)
 server=http.server.HTTPServer(('127.0.0.1',0),Handler);thread=threading.Thread(target=server.serve_forever,daemon=True);thread.start()
 url=f'http://127.0.0.1:{server.server_port}/guide.xml.gz?token=synthetic-secret'
 try:
  call('media-epg-source',args,url);assert cached.read_bytes()==old,'Source edit removed valid cache'
  result,p=call('media-epg-refresh',args);assert 'synthetic-secret' not in p.stdout+p.stderr
  result,_=call('media-epg-status',args);assert len(requests)==1 and result.get('cache')==str(cached)
  Handler.fail=True;old=cached.read_bytes();call('media-epg-refresh',args,ok=False);assert cached.read_bytes()==old
  assert not list(games.glob('media/.retrorun-cache/*/.source-*'))
 finally:server.shutdown();thread.join()
 # Curated source IDs are validated, and never expose private URL credentials.
 result,_=call('media-epg-choice',[*args,'--value','epgshare-it']);assert result.get('choice')=='epgshare-it' and result.get('configured')=='true'
 presets={c.get('id') for c in result.findall('epgChoice')};assert {'epgshare-it','epgshare-fr','epgshare-be','epgshare-de','tvit-it'}<=presets
 call('media-epg-choice',[*args,'--value','../../bad'],ok=False)
 call('media-epg-choice',[*args,'--value','playlist:99'],ok=False)
 call('media-epg-source',args,str(guide));result,_=call('media-epg-status',args);assert result.get('choice')=='custom','Custom must override preset'
 # Country and provider are per-playlist; existing custom URLs keep priority.
 result,_=call('media-epg-country',[*args,'--value','it'])
 assert result.get('country')=='it' and result.get('choice')=='auto'
 assert len(result.findall('epgCountry'))==10
 call('media-epg-country',[*args,'--value','../bad'],ok=False)
 result,_=call('media-epg-choice',[*args,'--value','freeepg']);assert result.get('choice')=='freeepg'
 call('media-epg-source',args,str(guide));result,_=call('media-epg-status',args)
 assert result.get('country')=='it' and result.get('choice')=='custom'
 # Header discovery on refresh preserves user override and explicit OFF.
 call('media-epg-enable',[*args,'--value','false'])
 a='https://example.invalid/a.xml?token=private-fixture';b='https://example.invalid/b.xml'
 body='#EXTINF:-1 tvg-id="fixture-id",Channel\nhttps://example.invalid/live\n'
 playlist.write_text('#EXTM3U url-tvg="'+a+','+b+'"\n'+body);call('media-refresh',args)
 result,p=call('media-epg-status',args);assert result.get('choice')=='custom' and result.get('enabled')=='false'
 assert a not in p.stdout+p.stderr and 'private-fixture' not in p.stdout+p.stderr
 call('media-epg-choice',[*args,'--value','playlist:1']);result,_=call('media-epg-status',args);assert result.get('choice')=='playlist:1'
 playlist.write_text('#EXTM3U url-tvg="'+b+','+a+'"\n'+body);call('media-refresh',args)
 result,_=call('media-epg-status',args);assert result.get('choice')=='playlist:0','Selected source must survive header reorder'
 playlist.write_text('#EXTM3U\n'+body);call('media-refresh',args)
 result,_=call('media-epg-status',args);assert result.get('configured')=='false'
 # New import automatically discovers guide without downloading it during import.
 playlist2=games/'media/Automatic.m3u';playlist2.write_text('#EXTM3U x-tvg-url="'+a+'"\n'+body)
 call('media-import',['--filename','Automatic.m3u']);result,_=call('media-list')
 automatic=next(n.get('id') for n in result.findall('playlist') if n.get('name')=='Automatic')
 result,_=call('media-epg-status',['--identifier',automatic]);assert result.get('choice')=='playlist:0' and result.get('enabled')=='true' and not result.get('country'),'Country leaked between playlists'
 # Legacy v1 catalog remains readable, even with no tvg metadata.
 import struct
 n=lambda x:struct.pack('<I',x)
 field=lambda s:n(len(s.encode()))+s.encode()
 result,_=call('media-open',args);catalog=pathlib.Path(result.get('catalog'));catalog.write_bytes(b'RRMEDIA1'+n(1)+n(1)+field('Group')+field('Legacy')+field('https://example.invalid/legacy')+n(0))
 result,_=call('media-open',args);assert result.get('entries')=='1'
print('EPG service configuration/local gzip/HTTP cache/failure preservation/disabled/secrets/legacy catalog passed')
