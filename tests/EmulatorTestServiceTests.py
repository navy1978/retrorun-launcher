"""Actual OS worker/core manager; no network, copyrighted ROM or device required."""
import hashlib,json,os,pathlib,subprocess,sys,tempfile,unittest,xml.etree.ElementTree as ET
SERVICE,CORE=map(lambda x:str(pathlib.Path(x).resolve()),sys.argv[1:3]);del sys.argv[1:3]
class TestSuite(unittest.TestCase):
 def setUp(self):
  self.tmp=tempfile.TemporaryDirectory();self.addCleanup(self.tmp.cleanup);self.root=pathlib.Path(self.tmp.name);self.games=self.root/'games';self.games.mkdir();self.config=self.root/'config';self.config.mkdir()
  self.core=self.root/'core.so';self.core.write_bytes(b'fixture core');self.systems=self.root/'systems.xml';self.systems.write_text(f'<systemList><system><name>gb</name><fullname>Game Boy</fullname><path>{self.games}/gb</path><extension>.gb</extension><retrorun><executable>/bin/true</executable><core>{self.core}</core><saveDirectory>{self.games}/saves</saveDirectory></retrorun></system><system><name>snes</name><fullname>SNES</fullname><path>{self.games}/snes</path></system></systemList>')
  self.entry=dict(id='fixture',system='gb',name='Fixture',type='test',license='CC0-1.0',license_url='https://example.invalid/license',license_notice='Synthetic test fixture, CC0',source='https://example.invalid/',download='https://example.invalid/test.gb',file='fixture.gb',archive='none',sha256=hashlib.sha256(b'abc').hexdigest(),payload_sha256=hashlib.sha256(b'abc').hexdigest(),max_bytes=1024)
  self.manifest=self.root/'catalog.json';self.manifest.write_text(json.dumps(dict(version=1,entries=[self.entry])))
  self.rom=self.games/'.retrorun/test-roms/gb/fixture/fixture.gb';self.rom.parent.mkdir(parents=True);self.rom.write_bytes(b'abc')
 def call(self,op,ok=True,**kw):
  cmd=[SERVICE,'--operation',op,'--root',str(self.games),'--preferences',str(self.config),'--systems',str(self.systems),'--core',CORE,'--manifest',str(self.manifest),'--key','fixture']
  for k,v in kw.items():cmd+=['--'+k,str(v)]
  p=subprocess.run(cmd,capture_output=True,text=True,timeout=15);self.assertEqual(p.returncode,0 if ok else 1,p.stdout+p.stderr)
  text='\n'.join(l for l in p.stdout.splitlines() if not l.startswith('RETRORUN_'));return ET.fromstring(text)
 def receipt(self,milliseconds=6000,code=0,launched=True):
  (self.config/'test-suite/execution.xml').write_text(f'<execution launched="{int(launched)}" milliseconds="{milliseconds}" exit="{code}" signal="0" interrupted="0"/>')
 def test_offline_normal_launch_and_return(self):
  r=self.call('tests-list');self.assertEqual(len(r.findall('system')),2);self.assertEqual(r.find('test').get('status'),'DOWNLOADED')
  r=self.call('tests-prepare');args=[a.text for a in r.findall('launch/arg')];self.assertIn(str(self.core),args);self.assertIn(str(self.rom),args);self.assertEqual(args[0],'/bin/true');self.assertIn('--start-new',args)
  self.receipt();self.assertEqual(self.call('tests-resume').find('test').get('status'),'TEST PASSED');self.assertEqual(self.call('tests-list').find('test').get('status'),'TEST PASSED')
  self.core.write_bytes(b'new core version');self.assertEqual(self.call('tests-list').find('test').get('status'),'DOWNLOADED')
 def test_short_nonzero_missing_receipt_and_corruption(self):
  for duration,code,launched in [(100,0,True),(6000,7,True),(6000,0,False)]:
   self.call('tests-prepare');self.receipt(duration,code,launched);self.assertEqual(self.call('tests-resume').find('test').get('status'),'TEST FAILED')
  self.call('tests-prepare');self.assertEqual(self.call('tests-resume').find('test').get('status'),'TEST FAILED')
  self.rom.write_bytes(b'bad');self.assertIn('checksum',self.call('tests-prepare',False).get('error',''))
 def test_batch_cache_and_delete(self):
  self.call('tests-batch');self.assertEqual(self.call('tests-next').get('next'),'fixture');self.call('tests-prepare');self.receipt();self.assertEqual(self.call('tests-resume').get('batch'),'true');r=self.call('tests-next');self.assertEqual(r.get('complete'),'true');self.assertEqual(r.find('test').get('status'),'TEST PASSED')
  self.call('tests-delete');self.assertFalse(self.rom.exists());self.assertEqual(self.call('tests-list').find('test').get('status'),'NOT DOWNLOADED')
 def test_missing_license_unavailable(self):
  del self.entry['license'];self.manifest.write_text(json.dumps(dict(version=1,entries=[self.entry])));self.assertEqual(self.call('tests-list').find('test').get('status'),'UNAVAILABLE');self.call('tests-download',False)
if __name__=='__main__':unittest.main()
