"""Local original fixtures only; no downloaded DOS binaries or network."""
import os,sys,subprocess,tempfile,pathlib,shutil,xml.etree.ElementTree as ET
service=pathlib.Path(sys.argv[1]).resolve()
with tempfile.TemporaryDirectory(prefix='rr-demoscene-') as tmp:
 root=pathlib.Path(tmp).resolve();prefs=root/'preferences';prefs.mkdir();library=root/'ROM Library/demoscene';library.mkdir(parents=True)
 (root/'system cores').mkdir();(root/'user cores').mkdir();core=root/'system cores/dosbox_pure_libretro.so';core.write_bytes(b'Original nonexecuted core fixture')
 config=root/'global.cfg';config.write_text('retrorun_pixel_perfect = true\ndosbox_pure_cycles = auto\nretrorun_log_level = DEBUG\n');original=config.read_bytes()
 frontend=shutil.which('true');assert frontend
 systems=root/'systems.xml';systems.write_text('<systemList><system><name>dos</name><fullname>DOS</fullname><path>'+str(root/'ROM Library/dos')+'</path><extension>.exe .zip</extension><retrorun><executable>'+frontend+'</executable><core>other.so</core><config>'+str(config)+'</config><systemCores>'+str(root/'system cores')+'</systemCores><userCores>'+str(root/'user cores')+'</userCores><systemDirectory>'+str(root/'BIOS')+'</systemDirectory></retrorun></system></systemList>')
 def call(op,**values):
  args=[str(service),'--operation',op,'--systems',str(systems),'--config',str(prefs)]
  for k,v in values.items():args+=['--'+k,str(v)]
  result=subprocess.run(args,capture_output=True,text=True,timeout=10);node=ET.fromstring(result.stdout);return result.returncode,node
 code,out=call('demoscene-list');assert code==0 and not out.findall('game') and out.attrib['root']==str(library),(code,ET.tostring(out))
 folder=library/'Second Reality & spaces';folder.mkdir();exe=folder/'SECOND.EXE';exe.write_bytes(b'Original fixture executable bytes');(folder/'REALITY.FC').write_bytes(b'Original support data')
 (folder/'demo.xml').write_text('<demo><executable>SECOND.EXE</executable><cycles>26800</cycles><options><option key="dosbox_pure_sblaster_type" value="sbpro2"/><option key="dosbox_pure_cpu_core" value="dynamic"/></options></demo>')
 (library/'gamelist.xml').write_text('<gameList><game><path>./Second Reality &amp; spaces/SECOND.EXE</path><name>Second Reality fixture</name><developer>Future Crew fixture</developer><releasedate>19930801000000</releasedate><desc>Original metadata fixture</desc><favorite>true</favorite></game></gameList>')
 code,out=call('demoscene-list');game=out.find('game');assert code==0 and game.attrib['name']=='Second Reality fixture' and game.attrib['developer']=='Future Crew fixture' and game.attrib['favorite']=='true',ET.tostring(out)
 assert list((prefs/'demoscene/cache').glob('*')),'Existing metadata cache was not used'
 code,out=call('demoscene-prepare',rom=exe);assert code==0,ET.tostring(out);launch=out.find('launch');args=[n.text for n in launch.findall('arg')]
 assert args[-1]==str(exe) and args[-2]==str(core) and args[0]==frontend,args
 runtime=pathlib.Path(args[args.index('-c')+1]);text=runtime.read_text();assert 'dosbox_pure_cycles = 26800' in text and 'dosbox_pure_sblaster_type = sbpro2' in text and 'retrorun_pixel_perfect = false' in text and 'dosbox_pure_cpu_core = dynamic' in text,text
 assert config.read_bytes()==original,'Global settings changed'
 # Fresh preparation revalidates content and rejects stale/unsafe selections.
 code,out=call('demoscene-prepare',rom=root/'outside.exe');assert code!=0
 (folder/'demo.xml').write_text('<demo><executable>../escape.exe</executable></demo>');code,out=call('demoscene-list');assert out.find('game').attrib['error']
 code,out=call('demoscene-prepare',rom=folder);assert code!=0
 (folder/'demo.xml').write_text('<demo><executable>SECOND.EXE</executable><cycles>0</cycles></demo>');code,out=call('demoscene-list');assert 'cycles' in out.find('game').attrib['error']
 (folder/'demo.xml').write_text('<demo><executable>SECOND.EXE</executable></demo>');core.unlink();code,out=call('demoscene-prepare',rom=exe);assert code!=0 and out.attrib['error']=='DOSBox Pure core not found.',ET.tostring(out)
 # A configured user core takes priority, including ordinary core symlinks.
 target=root/'actual-core.so';target.write_bytes(b'Fixture');(root/'user cores/dosbox_pure_libretro.so').symlink_to(target)
 code,out=call('demoscene-prepare',rom=exe);assert code==0,ET.tostring(out)
 # Metadata edits invalidate the existing cache; multiple startup candidates need a sidecar.
 gamelist=library/'gamelist.xml';gamelist.write_text(gamelist.read_text().replace('Second Reality fixture','Renamed production'))
 code,out=call('demoscene-list');assert out.find('game').attrib['name']=='Renamed production'
 (folder/'demo.xml').unlink();(folder/'SETUP.EXE').write_bytes(b'Original setup fixture')
 # Root gamelist explicitly identifies SECOND.EXE, so it still wins over SETUP.EXE.
 code,out=call('demoscene-list');assert not out.find('game').attrib['error']
 gamelist.unlink();code,out=call('demoscene-list');assert 'startup' in out.find('game').attrib['error']
 (folder/'SETUP.EXE').unlink();(folder/'SECOND.EXE').unlink();exe.symlink_to(root/'outside.exe')
 (folder/'demo.xml').write_text('<demo><executable>SECOND.EXE</executable></demo>');code,out=call('demoscene-list');assert out.find('game').attrib['error']
 exe.unlink();exe.write_bytes(b'Original fixture');(folder/'demo.xml').write_text('<demo><executable>SECOND.EXE</executable></demo>')
 blocked=prefs/'demoscene';blocked.chmod(0o500)
 try:
  code,out=call('demoscene-prepare',rom=exe);assert code!=0 or os.geteuid()==0,'Read-only preferences unexpectedly accepted'
 finally:blocked.chmod(0o700)
 video=library/'Video';video.mkdir();(video/'Demo with spaces.WEBM').write_bytes(b'Original dummy video fixture')
 (video/'metadata.xml').write_text('<gameList><game><path>Demo with spaces.WEBM</path><name>Video fixture</name><developer>Original author</developer></game></gameList>')
 code,out=call('demoscene-list');assert any(g.attrib['name']=='Video fixture' for g in out.findall('game'))
 code,out=call('demoscene-prepare',rom=video/'Demo with spaces.WEBM');assert code!=0 and 'Media player' in out.attrib['error']
 (prefs/'launcher.xml').write_text('<launcher><nativeTheme>neon-blue</nativeTheme></launcher>');new=root/'Another Demo Library';code,out=call('demoscene-setting',query=new);assert code==0
 settings=ET.parse(prefs/'launcher.xml');assert settings.findtext('nativeTheme')=='neon-blue' and settings.findtext('demoScenePath')==str(new)
 code,out=call('demoscene-list');assert code==0 and out.attrib['root']==str(new) and not out.findall('game')
print('Demo discovery, metadata/cache, Pure resolution, sidecars, safe argv, isolated settings and degraded cases passed')
