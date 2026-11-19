"""Real destination UI with two synthetic cards; never mounts or writes devices."""
from pathlib import Path
import json, os, shutil, subprocess, sys, tempfile

launcher, worker, service, script_probe, storage_probe = map(lambda p: Path(p).resolve(), sys.argv[1:])
with tempfile.TemporaryDirectory(prefix='rr-demo-card-ui-') as temporary:
    root = Path(temporary)
    cid = 'a' * 32
    sd1, sd2 = root/'sd1', root/'sd2'/cid
    sd1.mkdir(); sd2.mkdir(parents=True)
    resources = root/'resources'; resources.mkdir()
    (resources/'themes').symlink_to(launcher.parent/'resources/themes', target_is_directory=True)
    (resources/'demoscene').mkdir()
    entry = dict(id='card-demo', title='Card Demo', system='demoscene',
                 description='Original unexecuted fixture', developer='Fixture Crew',
                 license='Unlicense', license_url='https://example.invalid/license',
                 license_notice='Test fixture only', source_url='https://example.invalid/source',
                 download_url='https://example.invalid/movie.avi', sha256='a'*64,
                 archive_type='none', install_mode='direct', launch_file='movie.avi',
                 version='1', download_bytes=100, max_unpacked_bytes=100, media_type='video', release_date='19930801000000')
    (resources/'demoscene/catalog.json').write_text(json.dumps(dict(schema_version=1, catalog_version='fixture', games=[entry])))
    for source in [launcher, worker, service]: shutil.copy2(source, root/source.name)
    settings = root/'launcher.xml'
    settings.write_text('<launcher><gameStorage>sd2</gameStorage><approvedReadOnlyCards>'+cid+'</approvedReadOnlyCards><demoScenePath>'+str(sd2/'demoscene')+'</demoScenePath><animationLevel>off</animationLevel><uiSounds>false</uiSounds><sleepMinutes>0</sleepMinutes></launcher>')
    systems = root/'es_systems.cfg'
    systems.write_text('<systemList><system><name>dos</name><fullname>DOS</fullname><path>'+str(sd1/'dos')+'</path><extension>.zip</extension><command>/bin/false</command></system></systemList>')
    descriptor = root/'roots'; descriptor.write_text('sd1 '+str(sd1)+'\nsd2 '+str(sd2.parent)+'\n')
    mounts = root/'mounts'; mounts.write_text('/dev/mmcblk0p3 '+str(sd1)+' exfat rw 0 0\n/dev/mmcblk1p3 '+str(sd2)+' ext4 ro 0 0\n')
    trace = root/'text'; script = root/'steps'
    script.write_text('WAIT\nWAIT\nLeft\nLeft\nUp\nUp\nReturn\nPAUSE 800\nReturn\nReturn\nDown\nReturn\nWAIT\n')
    env = dict(os.environ, SDL_VIDEODRIVER='dummy', SDL_RENDER_DRIVER='software', SDL_AUDIODRIVER='dummy',
               LD_PRELOAD=str(storage_probe)+':'+str(script_probe), XDG_CACHE_HOME=str(root/'cache'),
               RR_TEST_STORAGE_ROOTS=str(descriptor), RR_TEST_STORAGE_MOUNTS=str(mounts),
               RR_TEST_STORAGE_TEXT=str(trace), RETRORUN_UI_SCRIPT=str(script))
    run = subprocess.run([str(root/launcher.name), str(systems)], env=env, capture_output=True, text=True, timeout=25)
    assert run.returncode == 0, (run.stdout[-2000:], run.stderr[-2000:])
    text = trace.read_text()
    assert 'SD1' in text and 'SD2' in text and 'Read-only' in text, text
    assert 'This card is mounted read-only. Choose a writable destination.' in ' '.join(text.split()), text
    assert not (sd1/'demoscene').exists() and not (sd2/'demoscene').exists()
    assert '<demoScenePath>'+str(sd2/'demoscene')+'</demoScenePath>' in settings.read_text()
print('Two-card destination chooser and explicit read-only refusal passed')
