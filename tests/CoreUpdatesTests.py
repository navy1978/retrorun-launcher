"""Actual HTTPS download, SHA-256/libretro validation and writable rollback."""
import pathlib,tempfile,subprocess,sys,hashlib,os,ssl,http.server,threading,functools
import xml.etree.ElementTree as ET
service=sys.argv[1]
with tempfile.TemporaryDirectory(prefix='retrorun-core-updates-') as tmp:
    root=pathlib.Path(tmp);stable=root/'stable';user=root/'user'
    stable.mkdir();user.mkdir()
    functions='retro_get_system_info retro_set_environment retro_init retro_deinit retro_load_game retro_unload_game retro_run retro_set_video_refresh retro_set_audio_sample retro_set_audio_sample_batch retro_set_input_poll retro_set_input_state retro_get_system_av_info retro_set_controller_port_device retro_reset retro_serialize_size retro_serialize retro_unserialize retro_cheat_reset retro_cheat_set retro_load_game_special retro_get_region retro_get_memory_data retro_get_memory_size'.split()
    code='unsigned retro_api_version(void){return 1;}\n'+''.join('void '+name+'(void){}\n' for name in functions)
    src=root/'core.c';src.write_text(code)
    core=root/'download.so';subprocess.run(['cc','-shared','-fPIC',str(src),'-o',str(core)],check=True,capture_output=True)
    (stable/'test_libretro.so').write_bytes(core.read_bytes())
    config=root/'systems.cfg';config.write_text('<systemList><system><name>test</name><fullname>Test</fullname><retrorun><core>test_libretro.so</core><systemCores>'+str(stable)+'</systemCores><userCores>'+str(user)+'</userCores></retrorun></system></systemList>')
    preferences=root/'retrorun-profiles.xml'
    manifest=root/'updates.xml'
    def request(operation,ok=True):
        env=dict(os.environ,SSL_CERT_FILE=str(root/'cert.pem'),NO_PROXY='localhost,127.0.0.1')
        args=[service,'--operation','cores-'+operation,'--systems',str(config),'--manifest',str(manifest)]
        if operation!='status':args+=['--system','test','--core','test_libretro.so']
        reply=subprocess.run(args,env=env,capture_output=True,timeout=20)
        assert (reply.returncode==0)==ok,(args,reply.stdout,reply.stderr)
        return ET.fromstring(reply.stdout)
    assert request('status').find('core').get('update')=='false'
    request('rollback',False)
    subprocess.run(['openssl','req','-x509','-newkey','rsa:2048','-nodes','-days','1','-subj','/CN=localhost','-addext','subjectAltName=DNS:localhost','-keyout',str(root/'key.pem'),'-out',str(root/'cert.pem')],check=True,capture_output=True)
    class Quiet(http.server.SimpleHTTPRequestHandler):
        def log_message(self,*args):pass
    server=http.server.ThreadingHTTPServer(('127.0.0.1',0),functools.partial(Quiet,directory=str(root)))
    context=ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER);context.load_cert_chain(root/'cert.pem',root/'key.pem')
    server.socket=context.wrap_socket(server.socket,server_side=True);thread=threading.Thread(target=server.serve_forever,daemon=True);thread.start()
    try:
        def update(checksum=None,version='fixture-1'):
            doc=ET.Element('coreUpdates',version='1');ET.SubElement(doc,'core',system='test',file='test_libretro.so',version=version,url='https://localhost:'+str(server.server_port)+'/download.so',sha256=checksum or hashlib.sha256(core.read_bytes()).hexdigest());ET.ElementTree(doc).write(manifest)
        update('0'*64);request('install',False);assert not (user/'test_libretro.so').exists()
        update();request('install');assert (user/'test_libretro.so').read_bytes()==core.read_bytes()
        assert (user/'test_libretro.so.provenance.xml').exists()
        first=(user/'test_libretro.so').read_bytes()
        src.write_text(code+'\nconst char fixture_version[]="second";\n');subprocess.run(['cc','-shared','-fPIC',str(src),'-o',str(core)],check=True,capture_output=True)
        update(version='fixture-2');request('install');assert (user/'test_libretro.so.previous').read_bytes()==first
        assert request('status').find('core').get('installedVersion')=='fixture-2'
        request('rollback');assert (user/'test_libretro.so').read_bytes()==first
        assert request('status').find('core').get('installedVersion')=='fixture-1'
        core.write_bytes(b'not an ELF core');update();request('install',False);assert (user/'test_libretro.so').read_bytes()==first
        preferences.write_text('<retroRunProfiles version="1"><system system="test" core="test_libretro.so" source="user"><setting key="keep" value="yes"/></system></retroRunProfiles>')
        request('restore');assert not (user/'test_libretro.so').exists();assert (stable/'test_libretro.so').read_bytes()==first
        saved=ET.parse(preferences).getroot().find('system');assert saved.get('source')=='system' and saved.find('setting').get('value')=='yes'
        request('rollback');assert ET.parse(preferences).getroot().find('system').get('source')=='user'
        assert request('status').find('core').get('installedVersion')=='fixture-1'
    finally:server.shutdown();server.server_close()
print('Core updates: HTTPS/SHA/ABI rejection, two installs, provenance, rollback and stable restoration passed')
