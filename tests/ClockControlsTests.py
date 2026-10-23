import os,subprocess,sys,tempfile,pathlib,xml.etree.ElementTree as ET
service=sys.argv[1]
def clock(value,valid):
    env=dict(os.environ,TZ='UTC')
    reply=subprocess.run([service,'--operation','clock-validate','--datetime',value],env=env,capture_output=True,timeout=5)
    root=ET.fromstring(reply.stdout)
    assert (reply.returncode==0)==valid,(value,reply.stdout)
    return root
assert clock('2026-10-23 20:15',True).get('epoch')=='1792786500'
for value in ('2026-02-30 12:00','2026-13-01 12:00','2026-10-23 24:00','1999-01-01 00:00','2026-10-23 20:15Z','garbage'):
    clock(value,False)
with tempfile.TemporaryDirectory() as tmp:
    config=pathlib.Path(tmp)/'retrorun.cfg'
    original='# Keep comment\nretrorun_audio_buffer = 512\nretrorun_achievements_token = private-fixture\n'
    config.write_text(original)
    def controls(operation,**kwargs):
        args=[service,'--operation','controls-'+operation,'--config',str(config)]
        for key,value in kwargs.items():args+=['--'+key,str(value)]
        reply=subprocess.run(args,capture_output=True,timeout=5);return reply,ET.fromstring(reply.stdout)
    reply,root=controls('status');assert reply.returncode==0 and len(root.findall('mapping'))==19
    assert b'private-fixture' not in reply.stdout
    reply,root=controls('set',key='retrorun_mapping_button_a',value='B');assert reply.returncode==0
    assert 'retrorun_mapping_button_a = B' in config.read_text()
    reply,root=controls('set',key='retrorun_mapping_button_a',value='INVALID');assert reply.returncode!=0
    reply,root=controls('set',key='retrorun_achievements_token',value='B');assert reply.returncode!=0
    controls('set',key='retrorun_mapping_button_a',value='')
    assert config.read_text()==original
    controls('set',key='retrorun_mapping_button_l1',value='TopRight')
    controls('reset');assert config.read_text()==original
print('Clock validation and controller configuration isolation passed')
