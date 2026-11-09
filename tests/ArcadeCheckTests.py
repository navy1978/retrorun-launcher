"""Local synthetic DAT/ROM fixtures: no copyrighted content or network."""
from pathlib import Path
import ctypes,ctypes.util,importlib.util,json,struct,subprocess,sys,tempfile,unittest,xml.etree.ElementTree as E,zipfile,zlib
WORKER=Path(sys.argv.pop(1)).resolve();ROOT=Path(__file__).resolve().parents[1]
spec=importlib.util.spec_from_file_location('datcompiler',ROOT/'tools/compile-arcade-dat.py');compiler=importlib.util.module_from_spec(spec);spec.loader.exec_module(compiler)
DATA={'own':b'own test program','shared':b'own shared data','bios':b'own test firmware'}
def rom(node,name,data,**extra):E.SubElement(node,'rom',name=name,size=str(len(data)),crc=f'{zlib.crc32(data):08x}',**extra)
class ArcadeCheckTests(unittest.TestCase):
 def setUp(self):
  self.tmp=tempfile.TemporaryDirectory(prefix='rr dependency ');self.addCleanup(self.tmp.cleanup);self.root=Path(self.tmp.name)
  self.games=self.root/'games';self.games.mkdir();self.bios=self.root/'bios';self.bios.mkdir();self.catalog=self.root/'catalog';self.cache=self.root/'cache'
  self.core=self.root/'fbneo_libretro.so';self.core.write_bytes(b'synthetic core identity')
  self.dat=self.root/'official-fixture.dat';self.game=self.games/'child.zip'
  root=E.Element('datafile');b=E.SubElement(root,'game',name='firmware',isbios='yes');E.SubElement(b,'description').text='Test Board';rom(b,'boot.bin',DATA['bios'])
  p=E.SubElement(root,'game',name='parent',romof='firmware');rom(p,'shared.bin',DATA['shared']);rom(p,'boot.bin',DATA['bios'],merge='boot.bin')
  g=E.SubElement(root,'game',name='child',cloneof='parent',romof='parent');E.SubElement(g,'description').text='Test Game';rom(g,'code.bin',DATA['own']);rom(g,'shared.bin',DATA['shared'],merge='shared.bin');rom(g,'boot.bin',DATA['bios'],merge='boot.bin')
  self.document=root;self.compile();self.zip(self.game,{'code.bin':DATA['own']})
 def compile(self):
  E.ElementTree(self.document).write(self.dat);compiler.compile_dat(self.dat,self.core,self.catalog/self.core.name,'fixture revision','https://example.invalid/official-fixture')
 def zip(self,path,files):
  path.parent.mkdir(parents=True,exist_ok=True)
  with zipfile.ZipFile(path,'w',compression=zipfile.ZIP_DEFLATED) as z:
   for n,d in files.items():z.writestr(n,d)
 def check(self,**extra):
  args=[str(WORKER),'--core',str(self.core),'--rom',str(self.game),'--bios',str(self.bios),'--cache',str(self.cache),'--catalog',str(self.catalog)]
  for k,v in extra.items():args+=['--'+k,str(v)]
  result=subprocess.run(args,capture_output=True,text=True,timeout=15);self.assertEqual(result.returncode,0,result.stderr)
  return E.fromstring(result.stdout)
 def split(self):
  self.zip(self.games/'parent.zip',{'shared.bin':DATA['shared']});self.zip(self.bios/'fbneo/firmware.zip',{'boot.bin':DATA['bios']})
 def test_full_nonmerged_and_crc_based_renaming(self):
  self.zip(self.game,{'renamed-program':DATA['own'],'x/shared':DATA['shared'],'bios-inside':DATA['bios']})
  self.assertEqual(self.check().get('status'),'ok');self.assertEqual(self.check().get('cached'),'true')
 def test_split_bios_and_parent_resolution(self):
  self.split();self.assertEqual(self.check().get('status'),'ok')
  (self.bios/'fbneo/firmware.zip').unlink();self.assertEqual(self.check().get('kind'),'bios')
  self.zip(self.bios/'firmware.zip',{'boot.bin':DATA['bios']});self.assertEqual(self.check().get('status'),'ok')
  (self.games/'parent.zip').unlink();self.assertEqual(self.check().get('kind'),'parent')
 def test_parent_can_reside_in_fbneo_system_directory(self):
  self.split();(self.games/'parent.zip').rename(self.bios/'fbneo/parent.zip');self.assertEqual(self.check().get('status'),'ok')
 def test_invalid_bios_is_distinct_from_absence(self):
  self.split();self.zip(self.bios/'fbneo/firmware.zip',{'boot.bin':b'wrong firmware'})
  self.assertEqual(self.check().get('kind'),'invalid')
 def test_cache_invalidates_corruption_core_and_dat_changes(self):
  self.split();self.assertEqual(self.check().get('status'),'ok');self.assertEqual(self.check().get('cached'),'true')
  self.zip(self.game,{'code.bin':b'wrong program!!'});self.assertEqual(self.check().get('kind'),'invalid')
  self.core.write_bytes(b'changed core version');self.assertEqual(self.check().get('status'),'unavailable')
  self.compile();(self.catalog/self.core.name/'records.bin').write_bytes(b'corrupt index');self.assertEqual(self.check().get('status'),'unavailable')
 def test_merged_contents_in_parent(self):
  self.zip(self.game,{});self.zip(self.games/'parent.zip',{'child/code.bin':DATA['own'],'shared.bin':DATA['shared'],'boot.bin':DATA['bios']})
  self.assertEqual(self.check().get('status'),'ok')
 def test_corrupt_archive_and_unknown_game(self):
  self.game.write_bytes(b'not zip');self.assertEqual(self.check().get('kind'),'invalid')
  self.game=self.games/'unknown.zip';self.zip(self.game,{'x':b'x'});self.assertEqual(self.check().get('status'),'unavailable')
 def test_missing_dat_and_unwritable_cache_are_nonfatal(self):
  self.split();self.cache.write_bytes(b'not a writable directory');self.assertEqual(self.check().get('status'),'ok')
  (self.catalog/self.core.name/'index.xml').unlink();self.assertEqual(self.check().get('status'),'unavailable')
 def test_bios_alternatives_never_require_all_variants(self):
  b=self.document.find("game[@name='firmware']");g=self.document.find("game[@name='child']")
  rom(b,'alternate.bin',b'another BIOS');rom(g,'alternate.bin',b'another BIOS',merge='alternate.bin');self.compile();self.split()
  self.assertEqual(self.check().get('status'),'unavailable');self.assertNotEqual(self.check().get('kind'),'bios')
 def test_mame_bios_variant_groups_and_same_directory_only(self):
  self.core=self.root/'mame2003_plus_libretro.so';self.core.write_bytes(b'MAME fixture')
  for r in self.document.find("game[@name='child']").findall('rom'):
   if r.get('name')=='boot.bin':r.set('bios','region-a')
  rom(self.document.find("game[@name='child']"),'alternative.bin',b'alternative firmware',bios='region-b')
  self.compile();self.zip(self.games/'parent.zip',{'shared.bin':DATA['shared']});self.zip(self.games/'firmware.zip',{'boot.bin':DATA['bios']})
  self.assertEqual(self.check().get('status'),'ok')
  (self.games/'firmware.zip').rename(self.bios/'firmware.zip');self.assertEqual(self.check().get('kind'),'bios')
 def test_patched_and_forced_bios_configuration_is_inconclusive(self):
  config=self.root/'retrorun.cfg';config.write_text('fbneo-allow-patched-romsets = enabled\n')
  self.assertEqual(self.check(config=config).get('status'),'unavailable')
 def test_incomplete_crc_and_chd_cannot_claim_success(self):
  self.split();g=self.document.find("game[@name='child']");g.find('rom').attrib.pop('crc');E.SubElement(g,'disk',name='disk',sha1='0'*40);self.compile()
  self.assertEqual(self.check().get('kind'),'data')
  (self.games/'child').mkdir();(self.games/'child/disk.chd').write_bytes(b'CHD fixture, not a real disk')
  self.assertEqual(self.check().get('status'),'unavailable')
 def test_unsupported_index_and_corrupt_result_cache(self):
  self.split();self.assertEqual(self.check().get('status'),'ok')
  entry=next(self.cache.glob('set-*.xml'));entry.write_bytes(b'broken cache')
  self.assertEqual(self.check().get('status'),'ok')
  index=self.catalog/self.core.name/'index.xml';doc=E.parse(index);doc.getroot().set('version','99');doc.write(index)
  self.assertEqual(self.check().get('status'),'unavailable')
 def test_oversized_member_is_unavailable_not_invalid_bios(self):
  self.zip(self.game,{'code.bin':DATA['own']});data=bytearray(self.game.read_bytes());central=data.index(b'PK\x01\x02');local=data.index(b'PK\x03\x04')
  struct.pack_into('<I',data,central+24,0xfffffff0);struct.pack_into('<I',data,local+22,0xfffffff0);self.game.write_bytes(data)
  self.assertEqual(self.check().get('status'),'unavailable')
 def test_7z_contents(self):
  name=ctypes.util.find_library('archive')
  if not name:self.skipTest('libarchive writer unavailable')
  lib=ctypes.CDLL(name);ptr=ctypes.c_void_p
  for fn in ['archive_write_new','archive_entry_new']:getattr(lib,fn).restype=ptr
  declarations={'archive_write_set_format_7zip':[ptr],'archive_write_open_filename':[ptr,ctypes.c_char_p],'archive_entry_set_pathname':[ptr,ctypes.c_char_p],'archive_entry_set_filetype':[ptr,ctypes.c_uint],'archive_entry_set_perm':[ptr,ctypes.c_int],'archive_entry_set_size':[ptr,ctypes.c_longlong],'archive_write_header':[ptr,ptr],'archive_write_data':[ptr,ptr,ctypes.c_size_t],'archive_entry_free':[ptr],'archive_write_close':[ptr],'archive_write_free':[ptr]}
  for fn,types in declarations.items():getattr(lib,fn).argtypes=types
  self.game=self.games/'child.7z';writer=lib.archive_write_new()
  try:
   if lib.archive_write_set_format_7zip(writer)!=0:self.skipTest('7z writer unsupported')
   self.assertEqual(lib.archive_write_open_filename(writer,str(self.game).encode()),0)
   for n,data in DATA.items():
    entry=lib.archive_entry_new();lib.archive_entry_set_pathname(entry,n.encode());lib.archive_entry_set_filetype(entry,0o100000);lib.archive_entry_set_perm(entry,0o644);lib.archive_entry_set_size(entry,len(data));self.assertEqual(lib.archive_write_header(writer,entry),0)
    block=ctypes.create_string_buffer(data);self.assertEqual(lib.archive_write_data(writer,block,len(data)),len(data));lib.archive_entry_free(entry)
   self.assertEqual(lib.archive_write_close(writer),0)
  finally:lib.archive_write_free(writer)
  self.assertEqual(self.check().get('status'),'ok')
 def test_compile_rejects_unsafe_or_duplicate_ids(self):
  E.SubElement(self.document,'game',name='../escape')
  with self.assertRaises(ValueError):self.compile()
if __name__=='__main__':unittest.main()
