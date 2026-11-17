"""Run the autonomous service against isolated cores/config/preferences fixtures."""
from pathlib import Path
import os
import shutil
import subprocess
import sys
import tempfile
import unittest
import xml.etree.ElementTree as ET

SERVICE=str(Path(sys.argv.pop(1)).resolve())


class CoreManagerTests(unittest.TestCase):
    def setUp(self):
        self.temp=tempfile.TemporaryDirectory(prefix='core service ')
        self.addCleanup(self.temp.cleanup)
        self.root=Path(self.temp.name)
        self.service=SERVICE
        for name in ('stable','user','roms','config'):
            (self.root/name).mkdir()
        self.systems=self.root/'systems.xml'
        self.prefs=self.root/'config/retrorun-profiles.xml'
        self.rom=self.root/'roms/game " & $(literal).gb'
        self.rom.write_bytes(b'')
        (self.root/'stable/one.so').write_bytes(b'fixture only')
        (self.root/'stable/two.so').write_bytes(b'fixture only')
        # Installed does not imply compatible; this must never appear.
        (self.root/'stable/unrelated.so').write_bytes(b'fixture only')
        self.base=self.root/'retrorun.cfg'
        self.base.write_text('# Base must remain intact\nretrorun_aspect_ratio = auto\nretrorun_fps_counter = disabled\ncore_private_option = "A value # preserved"\n')
        self.systems.write_text('''<systemList><system><name>gb</name><path>roms</path><retrorun>
            <core>one.so</core><systemCores>stable</systemCores><userCores>user</userCores>
            <config>retrorun.cfg</config>
            <coreOptions>catalog</coreOptions>
            <cores><core label="Alternative core">two.so</core></cores>
            </retrorun></system></systemList>''')

    def test_global_settings_without_a_selected_or_installed_core(self):
        (self.root/'stable/one.so').unlink()
        original=self.base.read_bytes()
        result=self.call('list-global',system='')
        self.assertTrue(result.findall('setting'))
        self.assertFalse(self.prefs.exists())
        self.call('set-global',system='',key='retrorun_pixel_perfect',value='true')
        setting=self.setting(self.call('list-global',system=''),'retrorun_pixel_perfect')
        self.assertEqual(setting.get('origin'),'global')
        self.assertEqual(setting.get('value'),'true')
        self.assertEqual(self.setting(self.call(),'retrorun_pixel_perfect').get('value'),'true')
        self.call('set-global',system='',key='retrorun_pixel_perfect',value='inherit')
        setting=self.setting(self.call('list-global',system=''),'retrorun_pixel_perfect')
        self.assertEqual(setting.get('overridden'),'false')
        self.call('set-global',system='',key='retrorun_pixel_perfect',value='bad',ok=False)
        self.assertEqual(self.base.read_bytes(),original)

    def test_frontend_settings_and_mappings_have_descriptions(self):
        result=self.call()
        settings=[item for item in result.findall('setting') if item.get('group')=='runtime']
        self.assertGreater(len(settings),20)
        for item in settings:self.assertTrue(item.get('description'),item.get('key'))

    def command(self,operation='list',*,game=False,core='',source='default',system='gb',key='',value='',scope=''):
        result=[self.service,'--operation',operation,'--systems',str(self.systems),
                '--preferences',str(self.prefs),'--system',system]
        if game:result+=['--rom',str(self.rom)]
        if operation=='set':result+=['--core',core,'--source',source]
        if operation in ('set-setting','set-global'):result+=['--key',key,'--value',value]
        if scope:result += ['--scope',scope]
        return result

    def call(self,operation='list',*,ok=True,**kwargs):
        proc=subprocess.run(self.command(operation,**kwargs),capture_output=True,timeout=5)
        self.assertEqual(proc.returncode,0 if ok else 1,proc.stdout+proc.stderr)
        root=ET.fromstring(proc.stdout)
        self.assertEqual(root.tag,'coreSelection')
        if not ok:self.assertIn('error',root.attrib)
        return root

    def watch_core_reads(self,path):
        if not sys.platform.startswith('linux'):self.skipTest('Linux inotify required for I/O boundary test')
        import ctypes
        libc=ctypes.CDLL(None,use_errno=True)
        fd=libc.inotify_init1(os.O_NONBLOCK|os.O_CLOEXEC)
        if fd<0:self.skipTest('inotify unavailable')
        self.addCleanup(os.close,fd)
        self.assertGreaterEqual(libc.inotify_add_watch(fd,os.fsencode(path),0x20),0)
        return fd

    @staticmethod
    def core_was_opened(fd):
        try:return bool(os.read(fd,4096))
        except BlockingIOError:return False

    def test_fresh_launch_does_not_read_whole_compatible_core_binaries(self):
        self.state_configuration()
        one=self.watch_core_reads(self.root/'stable/one.so')
        two=self.watch_core_reads(self.root/'stable/two.so')
        self.prepare_state(slot=-1)
        self.assertFalse(self.core_was_opened(one),'Fresh launch read the configured core to enumerate absent states')
        self.assertFalse(self.core_was_opened(two),'Fresh launch read an alternative core to enumerate absent states')

    def test_existing_state_still_verifies_core_without_catalog_identity(self):
        saves=self.state_configuration()
        self.saved_state(self.root/'stable/one.so',saves)
        watch=self.watch_core_reads(self.root/'stable/one.so')
        result=self.prepare_state(slot=-1)
        self.assertTrue(self.core_was_opened(watch),'Existing saved state skipped binary identity validation')
        self.assertEqual(result.find('state').get('compatibility'),'compatible')

    def test_managed_scope_precedence_and_legacy_isolation(self):
        original=self.base.read_bytes()
        self.call('set-setting',game=True,key='retrorun_pixel_perfect',value='true',scope='global')
        self.assertEqual(self.setting(self.call(game=True),'retrorun_pixel_perfect').get('origin'),'global')
        self.call('set-setting',game=True,key='retrorun_pixel_perfect',value='false',scope='core')
        self.assertEqual(self.setting(self.call(game=True),'retrorun_pixel_perfect').get('origin'),'core')
        self.call('set-setting',game=True,key='retrorun_pixel_perfect',value='true',scope='system')
        self.call('set-setting',game=True,key='retrorun_pixel_perfect',value='false',scope='game')
        self.assertEqual(self.setting(self.call(game=True),'retrorun_pixel_perfect').get('value'),'false')
        self.call('reset-profile',game=True)
        self.assertEqual(self.setting(self.call(game=True),'retrorun_pixel_perfect').get('value'),'true')
        self.call('reset-profile')
        self.assertEqual(self.setting(self.call(game=True),'retrorun_pixel_perfect').get('origin'),'core')
        self.call('set',game=True,core='two.so',source='system')
        self.assertEqual(self.setting(self.call(game=True),'retrorun_pixel_perfect').get('origin'),'global')
        self.assertEqual(self.base.read_bytes(),original)
        self.call('set-setting',game=True,key='retrorun_pixel_perfect',value='true',scope='invalid',ok=False)
        self.call('set-setting',key='retrorun_pixel_perfect',value='true',scope='game',ok=False)

    def test_runtime_scope_uses_actual_compatible_core(self):
        command=self.command('set-setting',game=True,key='retrorun_pixel_perfect',value='true',scope='core')+['--core','two.so']
        result=subprocess.run(command,capture_output=True,text=True);self.assertEqual(result.returncode,0,result.stdout)
        self.assertEqual(self.setting(self.call(game=True),'retrorun_pixel_perfect').get('value'),'')
        self.call('set',game=True,core='two.so',source='system')
        self.assertEqual(self.setting(self.call(game=True),'retrorun_pixel_perfect').get('value'),'true')
        result=subprocess.run(self.command('set-setting',game=True,key='retrorun_pixel_perfect',value='true',scope='core')+['--core','unrelated.so'],capture_output=True,text=True)
        self.assertEqual(result.returncode,1,result.stdout)

    def test_managed_mode_always_materializes_and_is_opt_in(self):
        self.assertEqual(self.call('resolve',game=True).get('config'),str(self.base))
        self.systems.write_text(self.systems.read_text().replace('<config>','<managedSettings>true</managedSettings><config>'))
        result=self.call('resolve',game=True)
        path=Path(result.get('config'))
        self.assertNotEqual(path,self.base)
        self.assertIn('retrorun_profile_mode = managed',path.read_text())
        self.assertIn('retrorun_profile_rom',path.read_text())
        self.assertNotIn('retrorun_profile_mode',self.base.read_text())

    @staticmethod
    def fingerprint(data):
        value=14695981039346656037
        for byte in data:
            value=((value^byte)*1099511628211)&((1<<64)-1)
        return f'{value:016x}'

    def saved_state(self,core,directory,slot=1,content=b'synthetic state'):
        import json,platform
        directory.mkdir(parents=True,exist_ok=True)
        path=directory/(self.rom.stem+'.rrstate.auto'+('' if slot==1 else '.latest' if slot==4 else str(slot-1)))
        path.write_bytes(content)
        stat=self.rom.stat()
        identity=str(self.rom.resolve())+'\n'+str(stat.st_size)+'\n'+str(stat.st_mtime_ns//10**9)+':'+str(stat.st_mtime_ns%10**9)+'\n'+str(stat.st_ctime_ns//10**9)+':'+str(stat.st_ctime_ns%10**9)
        record={'core':self.fingerprint(core.read_bytes()),'rom':self.fingerprint(identity.encode()),
                'platform':'aarch64' if platform.machine() in ('aarch64','arm64') else platform.machine(),
                'bytes':str(len(content)),'hash':self.fingerprint(content),'coreFile':core.name}
        Path(str(path)+'.identity').write_text('RRIDENTITY1\n'+''.join(key+' '+json.dumps(value)+'\n' for key,value in record.items()))
        return path

    def state_configuration(self):
        (self.root/'stable/two.so').write_bytes(b'different alternative build')
        tree=ET.parse(self.systems);launch=tree.getroot().find('system/retrorun')
        ET.SubElement(launch,'executable').text='/bin/true'
        ET.SubElement(launch,'saveDirectory').text='saves'
        ET.SubElement(launch,'legacySaveCore').text='one.so';tree.write(self.systems)
        return self.root/'saves'

    def prepare_state(self,state=None,slot=0,ok=True):
        command=self.command('prepare',game=True)+['--resume-slot',str(slot),'--firmware-ack','false']
        if state is not None:command+=['--resume-state',state]
        reply=subprocess.run(command,capture_output=True,timeout=5)
        self.assertEqual(reply.returncode,0 if ok else 1,reply.stdout+reply.stderr)
        return ET.fromstring(reply.stdout)

    def test_runtime_backend_inherits_and_game_override_selects_only_executable(self):
        self.state_configuration()
        for name in ('retrorun-go2','retrorun-sdl2'):
            path=self.root/name;path.write_text('#!/bin/sh\nexit 0\n');path.chmod(0o700)
        tree=ET.parse(self.systems);tree.getroot().find('system/retrorun/executable').text=str(self.root/'retrorun');tree.write(self.systems)
        self.base.write_text(self.base.read_text()+'retrorun_runtime_backend = go2\n')
        result=self.prepare_state(slot=0);args=[a.get('value') for a in result.findall('launch/arg')]
        self.assertEqual(args[0],str(self.root/'retrorun-go2'))
        self.call('set-setting',game=True,key='retrorun_runtime_backend',value='sdl2')
        result=self.prepare_state(slot=0);args=[a.get('value') for a in result.findall('launch/arg')]
        self.assertEqual(args[0],str(self.root/'retrorun-sdl2'))
        self.assertEqual(Path(result.find('launch').get('core')),self.root/'stable/one.so')
        self.call('set-setting',game=True,key='retrorun_runtime_backend',value='inherit')
        result=self.prepare_state(slot=0);self.assertEqual(result.find('launch/arg').get('value'),str(self.root/'retrorun-go2'))

    def test_original_core_resume_is_transient_and_legacy_files_are_preserved(self):
        root=self.state_configuration();legacy=self.saved_state(self.root/'stable/two.so',root)
        (root/'game.srm').write_bytes(b'legacy SRAM must not migrate')
        listing=self.call('states',game=True);state=listing.find('state')
        self.assertEqual(state.get('core'),'two.so');self.assertEqual(state.get('compatibility'),'compatible')
        result=self.prepare_state(state.get('id'),1)
        self.assertEqual(Path(result.find('launch').get('core')),self.root/'stable/two.so')
        args=[a.get('value') for a in result.findall('launch/arg')]
        target=root/'cores/system/two.so'
        self.assertEqual(args[args.index('-s')+1],str(target))
        self.assertEqual((target/legacy.name).read_bytes(),legacy.read_bytes())
        self.assertTrue(Path(str(target/legacy.name)+'.identity').is_file())
        self.assertFalse((target/'game.srm').exists());self.assertTrue((root/'game.srm').exists())
        self.assertFalse(self.prefs.exists());self.assertEqual(self.call().get('path'),str(self.root/'stable/one.so'))

    def test_same_numbered_slots_from_different_cores_are_distinct_and_missing_core_is_blocked(self):
        root=self.state_configuration()
        self.saved_state(self.root/'stable/one.so',root)
        alternative=self.saved_state(self.root/'stable/two.so',root/'cores/system/two.so',content=b'alternative slot')
        states=self.call('states',game=True).findall('state')
        self.assertEqual(len(states),2);self.assertEqual({s.get('slot') for s in states},{'1'})
        self.assertEqual(len({s.get('id') for s in states}),2)
        state=next(s for s in states if s.get('core')=='two.so')
        (self.root/'stable/two.so').unlink()
        states=self.call('states',game=True).findall('state')
        self.assertEqual(next(s for s in states if s.get('id')==state.get('id')).get('compatibility'),'incompatible')
        self.prepare_state(state.get('id'),1,ok=False);self.assertEqual(alternative.read_bytes(),b'alternative slot')

    def test_new_game_uses_selected_core_directory_and_refuses_forged_or_corrupt_resume(self):
        root=self.state_configuration();self.call('set',core='two.so',source='system')
        result=self.prepare_state(slot=0);args=[a.get('value') for a in result.findall('launch/arg')]
        self.assertEqual(args[args.index('-s')+1],str(root/'cores/system/two.so'))
        self.prepare_state('../../outside',1,ok=False)
        path=self.saved_state(self.root/'stable/two.so',root/'cores/system/two.so')
        state=self.call('states',game=True).find('state');path.write_bytes(b'corrupted bytes')
        self.prepare_state(state.get('id'),1,ok=False)

    def test_missing_default_can_resume_an_installed_original_alternative(self):
        root=self.state_configuration()
        self.saved_state(self.root/'stable/two.so',root/'cores/system/two.so')
        (self.root/'stable/one.so').unlink()
        chooser=self.prepare_state(slot=-1);self.assertEqual(chooser.get('chooseState'),'true')
        selected=chooser.find('state');self.assertEqual(selected.get('compatibility'),'compatible')
        launch=self.prepare_state(selected.get('id'),1)
        self.assertEqual(Path(launch.find('launch').get('core')),self.root/'stable/two.so')

    def test_archived_core_is_not_a_menu_choice_but_can_resume_its_states(self):
        root=self.state_configuration();self.saved_state(self.root/'stable/two.so',root/'cores/system/two.so')
        tree=ET.parse(self.systems);tree.getroot().find('system/retrorun/cores/core').set('stateOnly','true');tree.write(self.systems)
        self.assertNotIn('two.so',[c.get('core') for c in self.call().findall('option')])
        self.call('set',core='two.so',source='system',ok=False)
        state=self.call('states',game=True).find('state');self.assertEqual(state.get('core'),'two.so')
        result=self.prepare_state(state.get('id'),1);self.assertEqual(Path(result.find('launch').get('core')),self.root/'stable/two.so')

    def test_read_only_listing_is_compatible_installed_and_does_not_write(self):
        result=self.call()
        self.assertEqual([row.get('core') for row in result.findall('option')],[None,'one.so','two.so'])
        self.assertEqual(result.find('option').get('active'),'true')
        self.assertEqual(result.get('path'),str(self.root/'stable/one.so'))
        self.assertFalse(self.prefs.exists())
        self.assertFalse(Path(str(self.prefs)+'.lock').exists())

    def test_system_game_and_configured_precedence_and_independent_reset(self):
        self.call('set',core='two.so',source='system')
        result=self.call('resolve',game=True)
        self.assertEqual(result.get('path'),str(self.root/'stable/two.so'))
        self.assertEqual(result.get('origin'),'system')
        self.call('set',game=True,core='one.so',source='system')
        self.assertEqual(self.call('resolve',game=True).get('path'),str(self.root/'stable/one.so'))
        self.call('set')
        self.assertEqual(self.call('resolve',game=True).get('origin'),'game')
        self.call('set',game=True)
        self.assertEqual(self.call('resolve',game=True).get('origin'),'configured')

    def test_explicit_stable_bypasses_user_override(self):
        (self.root/'user/one.so').write_bytes(b'user fixture')
        self.assertEqual(self.call('resolve').get('path'),str(self.root/'user/one.so'))
        self.call('set',core='one.so',source='system')
        self.assertEqual(self.call('resolve').get('path'),str(self.root/'stable/one.so'))
        self.call('set',core='one.so',source='user')
        self.assertEqual(self.call('resolve').get('path'),str(self.root/'user/one.so'))

    def test_missing_selected_override_fails_closed_and_can_be_reset(self):
        path=self.root/'user/two.so';path.write_bytes(b'fixture')
        self.call('set',game=True,core='two.so',source='user');path.unlink()
        self.call('resolve',game=True,ok=False)
        result=self.call(game=True)
        self.assertIn('warning',result.attrib)
        self.call('set',game=True)
        self.assertEqual(self.call('resolve',game=True).get('origin'),'configured')

    def test_failed_choice_does_not_change_existing_preference(self):
        self.call('set',core='two.so',source='system')
        before=self.prefs.read_bytes()
        for core,source in [('unrelated.so','system'),('../one.so','system'),('one.so','user'),('one.so','unknown'),('one.so','default')]:
            self.call('set',core=core,source=source,ok=False)
            self.assertEqual(self.prefs.read_bytes(),before)

    def test_corrupt_oversized_and_symlink_preferences_are_preserved(self):
        for content in (b'broken',b'<retroRunProfiles version="9"/>',b'x'*(1024*1024+1)):
            self.prefs.write_bytes(content)
            self.call('set',ok=False)
            self.assertEqual(self.prefs.read_bytes(),content)
        self.prefs.unlink();self.prefs.symlink_to(self.systems)
        before=self.systems.read_bytes();self.call('set',ok=False)
        self.assertEqual(self.systems.read_bytes(),before)

    def test_metadata_activity_and_other_game_preferences_are_preserved(self):
        metadata=self.root/'config/gamelist.xml';metadata.write_text('favorite and statistics fixture')
        self.call('set',game=True,core='two.so',source='system')
        first=self.rom;self.rom=self.root/'roms/other.gb';self.rom.write_bytes(b'')
        self.call('set',game=True,core='one.so',source='system')
        self.call('set',game=True)
        self.rom=first
        self.assertEqual(self.call('resolve',game=True).get('path'),str(self.root/'stable/two.so'))
        self.assertEqual(metadata.read_text(),'favorite and statistics fixture')
        self.assertEqual(os.stat(self.prefs).st_mode & 0o777,0o600)

    def test_unknown_system_and_malformed_arguments_fail(self):
        self.call(system='absent',ok=False)
        result=subprocess.run(self.command()+['--unexpected','value'],capture_output=True,timeout=5)
        self.assertEqual(result.returncode,1)
        self.assertIn('error',ET.fromstring(result.stdout).attrib)

    @staticmethod
    def setting(result,key):
        return next(item for item in result.findall('setting') if item.get('key')==key)

    def test_system_launch_defaults_are_scoped_and_game_overridable(self):
        document=ET.parse(self.systems);launch=document.getroot().find('system/retrorun')
        ET.SubElement(ET.SubElement(launch,'defaults'),'setting',key='retrorun_tate_mode',value='enabled')
        document.write(self.systems);self.base.write_text('retrorun_tate_mode = disabled\n')
        before=self.base.read_bytes()
        setting=self.setting(self.call(game=True),'retrorun_tate_mode')
        self.assertEqual((setting.get('value'),setting.get('overridden')),('enabled','false'))
        result=self.call('resolve',game=True)
        self.assertIn('retrorun_tate_mode = enabled',Path(result.get('config')).read_text())
        self.call('set-setting',game=True,key='retrorun_tate_mode',value='disabled')
        setting=self.setting(self.call(game=True),'retrorun_tate_mode')
        self.assertEqual(setting.get('value'),'disabled')
        self.assertEqual(setting.find('choice').get('display'),'Enabled')
        self.call('set-setting',game=True,key='retrorun_tate_mode',value='inherit')
        self.assertEqual(self.setting(self.call(game=True),'retrorun_tate_mode').get('value'),'enabled')
        launch.remove(launch.find('defaults'));document.write(self.systems)
        self.assertEqual(self.setting(self.call(game=True),'retrorun_tate_mode').get('value'),'disabled')
        self.assertEqual(self.base.read_bytes(),before)

    def test_runtime_values_report_real_inheritance_not_assumed_defaults(self):
        result=self.call(game=True)
        ratio=self.setting(result,'retrorun_aspect_ratio')
        self.assertEqual((ratio.get('value'),ratio.get('origin'),ratio.get('overridden')),('auto','configured','false'))
        self.assertEqual(ratio.find('choice').get('label'),'Auto (system)')
        self.assertEqual(ratio.find('choice').get('display'),'Auto (core)')
        fps=self.setting(result,'retrorun_fps_counter')
        self.assertEqual((fps.get('value'),fps.get('positive')),('false','false'))
        auto_save=self.setting(result,'retrorun_auto_save')
        self.assertEqual((auto_save.get('origin'),auto_save.get('display')),('runtime','Auto'))

    def test_known_auto_default_remains_distinct_from_an_explicit_auto_override(self):
        self.base.write_text('# No aspect ratio configured\n')
        ratio=self.setting(self.call(game=True),'retrorun_aspect_ratio')
        self.assertEqual((ratio.get('value'),ratio.get('display'),ratio.get('origin')),('auto','Auto (core)','runtime'))
        self.assertEqual(ratio.find('choice').get('active'),'true')
        self.call('set-setting',game=True,key='retrorun_aspect_ratio',value='auto')
        self.call('set-setting',key='retrorun_aspect_ratio',value='4:3')
        ratio=self.setting(self.call(game=True),'retrorun_aspect_ratio')
        self.assertEqual((ratio.get('value'),ratio.get('origin')),('auto','game'))
        self.assertEqual(ratio.find('choice').get('display'),'4:3')
        self.call('set-setting',game=True,key='retrorun_aspect_ratio',value='inherit')
        self.assertEqual(self.setting(self.call(game=True),'retrorun_aspect_ratio').get('value'),'4:3')

    def test_per_key_rom_override_and_inherit_follow_later_system_changes(self):
        self.call('set-setting',key='retrorun_aspect_ratio',value='4:3')
        self.call('set-setting',game=True,key='retrorun_fps_counter',value='true')
        result=self.call(game=True)
        self.assertEqual(self.setting(result,'retrorun_aspect_ratio').get('value'),'4:3')
        self.assertEqual(self.setting(result,'retrorun_fps_counter').get('origin'),'game')
        self.call('set-setting',key='retrorun_aspect_ratio',value='1:1')
        self.assertEqual(self.setting(self.call(game=True),'retrorun_aspect_ratio').get('value'),'1:1')
        self.call('set-setting',game=True,key='retrorun_aspect_ratio',value='3:2')
        self.call('set-setting',key='retrorun_aspect_ratio',value='16:9')
        self.assertEqual(self.setting(self.call(game=True),'retrorun_aspect_ratio').get('value'),'3:2')
        self.call('set-setting',game=True,key='retrorun_aspect_ratio',value='inherit')
        result=self.call(game=True)
        self.assertEqual(self.setting(result,'retrorun_aspect_ratio').get('value'),'16:9')
        self.assertEqual(self.setting(result,'retrorun_fps_counter').get('value'),'true')

    def test_derived_config_is_atomic_private_and_keeps_all_unmanaged_base_values(self):
        original=self.base.read_bytes()
        self.call('set-setting',key='retrorun_aspect_ratio',value='4:3')
        self.call('set-setting',game=True,key='retrorun_aspect_ratio',value='1:1')
        result=self.call('resolve',game=True)
        path=Path(result.get('config'));text=path.read_text()
        self.assertTrue(text.startswith(original.decode()))
        self.assertIn('retrorun_aspect_ratio = 1:1',text)
        self.assertEqual(self.base.read_bytes(),original)
        self.assertEqual(path.stat().st_mode & 0o777,0o600)
        stat=path.stat();self.call('resolve',game=True)
        self.assertEqual(path.stat().st_mtime_ns,stat.st_mtime_ns,'Unchanged profiles should not be rewritten')

    def test_core_and_settings_overrides_do_not_erase_each_other(self):
        self.call('set-setting',game=True,key='retrorun_pixel_perfect',value='true')
        self.call('set',game=True,core='two.so',source='system')
        self.call('set',game=True)
        self.assertEqual(self.setting(self.call(game=True),'retrorun_pixel_perfect').get('value'),'true')
        self.call('set',core='two.so',source='system')
        self.call('reset-profile',game=True)
        result=self.call('resolve',game=True)
        self.assertEqual(result.get('path'),str(self.root/'stable/two.so'))
        self.assertEqual(result.get('config'),str(self.base))

    def test_invalid_setting_or_invalid_base_never_commits_partial_preferences(self):
        self.call('set-setting',key='retrorun_aspect_ratio',value='4:3');before=self.prefs.read_bytes()
        for key,value in [('unknown_key','true'),('retrorun_aspect_ratio','4:3\nother=true'),('retrorun_auto_save','maybe')]:
            self.call('set-setting',key=key,value=value,ok=False)
            self.assertEqual(self.prefs.read_bytes(),before)
        self.base.unlink()
        self.call('set-setting',key='retrorun_aspect_ratio',value='1:1',ok=False)
        self.assertEqual(self.prefs.read_bytes(),before)

    def test_two_nested_roms_with_same_filename_do_not_share_overrides(self):
        self.call('set-setting',game=True,key='retrorun_aspect_ratio',value='4:3')
        self.rom=self.root/'roms/nested'/self.rom.name;self.rom.parent.mkdir();self.rom.touch()
        ratio=self.setting(self.call(game=True),'retrorun_aspect_ratio')
        self.assertEqual((ratio.get('value'),ratio.get('overridden')),('auto','false'))

    def catalog(self,core='one.so',values=('fast','accurate')):
        path=self.root/'stable'/core;stamp=path.stat()
        root=ET.Element('coreOptions',core=core,bytes=str(stamp.st_size),modified=str(stamp.st_mtime_ns))
        option=ET.SubElement(root,'option',key='fixture_quality',label='Core quality',default=values[0],description='Quality explanation <&> UTF-8: qualità',category='Picture')
        for value in values:ET.SubElement(option,'value',id=value,label=value.title())
        directory=self.root/'catalog';directory.mkdir(exist_ok=True)
        path=directory/(core+'.xml');ET.ElementTree(root).write(path)
        return path

    def test_verified_core_values_inherit_and_reach_the_derived_configuration(self):
        self.catalog()
        option=self.setting(self.call(game=True),'fixture_quality')
        self.assertEqual(option.get('description'),'Quality explanation <&> UTF-8: qualità')
        self.assertEqual(option.get('category'),'Picture')
        self.assertEqual((option.get('group'),option.get('origin'),option.get('value')),('core','core','fast'))
        self.call('set-setting',key='fixture_quality',value='accurate')
        self.call('set-setting',game=True,key='fixture_quality',value='fast')
        option=self.setting(self.call(game=True),'fixture_quality')
        self.assertEqual(option.find('choice').get('display'),'Accurate')
        result=self.call('resolve',game=True)
        self.assertIn('fixture_quality = fast',Path(result.get('config')).read_text())
        self.call('set-setting',game=True,key='fixture_quality',value='inherit')
        self.assertEqual(self.setting(self.call(game=True),'fixture_quality').get('value'),'accurate')

    def installed_helper(self):
        binary=self.root/'prefix/bin/retrorun-core-manager'
        binary.parent.mkdir(parents=True)
        shutil.copy2(SERVICE,binary);self.service=str(binary)
        return binary.parent

    def test_legacy_config_discovers_installed_data_without_rewriting_config(self):
        binary_directory=self.installed_helper()
        catalog=self.catalog()
        destination=binary_directory.parent/'share/retrorun-core-manager/core-options'
        destination.mkdir(parents=True);shutil.copy2(catalog,destination/catalog.name)
        document=ET.parse(self.systems)
        launch=document.getroot().find('system/retrorun');launch.remove(launch.find('coreOptions'))
        document.write(self.systems);before=self.systems.read_bytes()
        self.assertEqual(self.setting(self.call(),'fixture_quality').get('value'),'fast')
        self.assertEqual(self.systems.read_bytes(),before)
        self.assertFalse(self.prefs.exists())

    def test_sibling_catalog_and_explicit_path_keep_priority_over_installed_data(self):
        binary_directory=self.installed_helper()
        catalog=self.catalog()
        sibling=binary_directory/'core-options';sibling.mkdir();shutil.copy2(catalog,sibling/catalog.name)
        shared=binary_directory.parent/'share/retrorun-core-manager/core-options'
        shared.mkdir(parents=True)
        doc=ET.parse(catalog);doc.getroot().find('option').set('default','accurate');doc.write(shared/catalog.name)
        config=ET.parse(self.systems);launch=config.getroot().find('system/retrorun')
        launch.remove(launch.find('coreOptions'));config.write(self.systems)
        self.assertEqual(self.setting(self.call(),'fixture_quality').get('value'),'fast')
        ET.SubElement(launch,'coreOptions').text=str(shared);config.write(self.systems)
        self.assertEqual(self.setting(self.call(),'fixture_quality').get('value'),'accurate')

    def test_switching_core_preserves_but_does_not_apply_other_core_overrides(self):
        self.catalog();self.catalog('two.so',('low','high'))
        self.call('set-setting',game=True,key='fixture_quality',value='accurate')
        self.call('set',game=True,core='two.so',source='system')
        self.assertEqual(self.setting(self.call(game=True),'fixture_quality').get('value'),'low')
        self.call('set-setting',game=True,key='fixture_quality',value='high')
        self.call('set',game=True,core='one.so',source='system')
        self.assertEqual(self.setting(self.call(game=True),'fixture_quality').get('value'),'accurate')

    def test_stale_core_metadata_cannot_apply_old_core_options_and_can_be_reset(self):
        self.catalog();self.call('set-setting',game=True,key='fixture_quality',value='accurate')
        (self.root/'stable/one.so').write_bytes(b'a different build')
        listing=self.call(game=True)
        self.assertIn('warning',listing.attrib)
        self.assertFalse(any(s.get('group')=='core' for s in listing.findall('setting')))
        self.call('resolve',game=True,ok=False)
        self.call('reset-profile',game=True)
        self.call('resolve',game=True)

    def test_unknown_or_unsafe_core_values_are_not_saved(self):
        path=self.catalog();self.call('set-setting',game=True,key='fixture_quality',value='accurate')
        before=self.prefs.read_bytes()
        self.call('set-setting',game=True,key='fixture_quality',value='unsupported',ok=False)
        self.assertEqual(before,self.prefs.read_bytes())
        doc=ET.parse(path);doc.getroot().find('option').set('key','injected\nsetting');doc.write(path)
        self.assertFalse(any(s.get('group')=='core' for s in self.call().findall('setting')))

    def test_unlisted_registered_default_does_not_invent_a_selectable_value(self):
        path=self.catalog();doc=ET.parse(path);doc.getroot().find('option').set('default','automatic-internal');doc.write(path)
        option=self.setting(self.call(),'fixture_quality')
        self.assertEqual(option.get('value'),'automatic-internal')
        self.assertEqual([v.get('value') for v in option.findall('choice')],['inherit','fast','accurate'])
        self.call('set-setting',key='fixture_quality',value='automatic-internal',ok=False)


    def test_flycast_manual_core_and_options_are_protected_from_catalog(self):
        (self.root/'stable/flycast2022_libretro.so').write_bytes(b'fixture only')
        doc=ET.parse(self.systems);launch=doc.getroot().find('system/retrorun');launch.find('core').text='flycast2022_libretro.so';doc.write(self.systems)
        self.call('set',core='flycast2022_libretro.so',source='system')
        self.call('set-setting',key='retrorun_flycast_game_profile',value='best_validated')
        self.call('set-setting',key='retrorun_audio_stable_buffer',value='false')
        resolved=self.call('resolve',game=True);text=Path(resolved.get('config')).read_text()
        self.assertIn('retrorun_flycast_manual_overrides',text)
        self.assertIn('retrorun_flycast_core_variant',text)
        self.assertIn('retrorun_audio_stable_buffer',text)
        self.assertIn('retrorun_flycast_game_profile = best_validated',text)

if __name__=='__main__':unittest.main()
