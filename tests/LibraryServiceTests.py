"""Exercise disk-backed search without rendering, networking or real ROMs."""
from pathlib import Path
import os, subprocess, sys, tempfile, unittest
import xml.etree.ElementTree as ET
SERVICE=str(Path(sys.argv.pop(1)).resolve())

class LibraryServiceTests(unittest.TestCase):
    def setUp(self):
        self.temp=tempfile.TemporaryDirectory();self.addCleanup(self.temp.cleanup)
        self.root=Path(self.temp.name);self.cache=self.root/'cache';self.config=self.root/'systems.xml'
        systems=[]
        for name in ('gb','nes'):
            path=self.root/name;path.mkdir()
            for title in ('Mario World','Puzzle Test','Quotes & $(literal)'):
                (path/(title+'.'+name)).touch()
            systems.append(f'<system><name>{name}</name><fullname>{name.upper()}</fullname><path>{path}</path><extension>.{name}</extension><command>/bin/false</command></system>')
        self.config.write_text('<systemList>'+''.join(systems)+'</systemList>')
    def query(self,query,refresh=False):
        result=subprocess.run([SERVICE,'--operation','search','--systems',str(self.config),'--cache',str(self.cache),'--query',query,'--refresh','true' if refresh else 'false'],capture_output=True,timeout=10)
        self.assertEqual(result.returncode,0,result.stdout+result.stderr)
        return ET.fromstring(result.stdout)
    def activity(self, operation, *extra):
        return subprocess.run([SERVICE,'--operation',operation,'--activity',str(self.root/'activity.xml'),
            '--system','gb','--rom','/fixture.gb','--launched','123',*extra],capture_output=True,timeout=5)
    def test_stage_does_not_publish_until_supervisor_commits(self):
        file=self.root/'activity.xml'
        result=self.activity('stage')
        self.assertEqual(result.returncode,0,result.stdout)
        pending=Path(ET.fromstring(result.stdout).get('pending'))
        self.assertEqual(pending,Path(str(file)+'.pending'))
        self.assertFalse(file.exists())
        self.assertEqual(ET.parse(pending).getroot().find('game').get('sessionPending'),'true')
        pending.rename(file) # same commit point as the libc session supervisor
        result=self.activity('finish','--seconds','42','--outcome','clean')
        self.assertEqual(result.returncode,0,result.stdout)
        game=ET.parse(file).getroot().find('game')
        self.assertEqual((game.get('lastSessionSeconds'),game.get('sessionPending')),('42','false'))
    def test_desktop_record_finish_and_invalid_request_preserve_history(self):
        result=self.activity('record-finish','--seconds','4','--outcome','clean')
        self.assertEqual(result.returncode,0,result.stdout)
        file=self.root/'activity.xml';before=file.read_bytes()
        result=self.activity('record-finish','--seconds','-1','--outcome','clean')
        self.assertNotEqual(result.returncode,0)
        self.assertEqual(file.read_bytes(),before)
    def test_cross_system_token_query_and_literal_characters(self):
        root=self.query('WORLD mario')
        self.assertEqual(root.get('total'),'2')
        self.assertEqual({g.get('system') for g in root.findall('game')},{'gb','nes'})
        self.assertEqual(self.query('$(literal)').get('total'),'2')
        self.assertEqual(self.query('not present').get('total'),'0')
    def test_cached_query_does_not_rescan_and_explicit_refresh_updates_index(self):
        self.assertEqual(self.query('mario').get('cached'),'false')
        for rom in self.root.glob('*/Mario*'):rom.unlink()
        root=self.query('mario')
        self.assertEqual((root.get('cached'),root.get('total')),('true','2'))
        self.assertEqual(self.query('mario',True).get('total'),'0')
    def test_large_library_limits_results_and_preserves_total(self):
        for i in range(1500):(self.root/'gb'/f'Fixture {i:04d}.gb').touch()
        root=self.query('fixture')
        self.assertEqual(root.get('total'),'1500')
        self.assertEqual(len(root.findall('game')),100)
    def test_corrupt_or_wrong_version_cache_recovers(self):
        self.query('mario');index=next(self.cache.glob('search-*.xml'));index.write_text('broken')
        self.assertEqual(self.query('mario').get('total'),'2')
        doc=ET.parse(index);doc.getroot().set('version','99');doc.write(index)
        self.assertEqual(self.query('mario').get('cached'),'false')
    def test_session_completion_is_idempotent_and_rejects_bad_numbers(self):
        activity=self.root/'activity.xml'
        activity.write_text('<activity version="1"><game system="gb" path="/fixture.gb" launched="123" count="1" sessionPending="true"/></activity>')
        args=[SERVICE,'--operation','finish','--activity',str(activity),'--system','gb','--rom','/fixture.gb','--launched','123','--seconds','42','--outcome','clean']
        result=subprocess.run(args,capture_output=True,text=True,timeout=5)
        self.assertEqual(result.returncode,0,result.stdout)
        self.assertEqual(ET.fromstring(result.stdout).get("updated"),"true")
        self.assertEqual(ET.parse(activity).getroot().find("game").get("lastSessionSeconds"),"42")
        second=subprocess.run(args,capture_output=True,text=True,timeout=5)
        self.assertEqual(ET.fromstring(second.stdout).get('updated'),'false')
        before=activity.read_bytes();args[args.index('--seconds')+1]='42junk'
        failed=subprocess.run(args,capture_output=True,text=True,timeout=5)
        self.assertEqual(failed.returncode,1);self.assertEqual(activity.read_bytes(),before)

    def test_no_unrelated_files_removed_by_index_rotation(self):
        self.cache.mkdir();keep=self.cache/'private-data.txt';keep.write_text('preserve')
        self.query('puzzle');self.assertEqual(keep.read_text(),'preserve')

if __name__=='__main__':unittest.main()
