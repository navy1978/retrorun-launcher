"""Destructive actions use disposable screenshots/history only."""
import sys,tempfile,subprocess,json
from pathlib import Path
import xml.etree.ElementTree as ET
service,library=map(Path,sys.argv[1:])
with tempfile.TemporaryDirectory(prefix='rr-activity-delete-') as temp:
    root=Path(temp);shots=root/'shots';shots.mkdir();outside=root/'keep.png';outside.write_bytes(b'keep')
    alias=root/'alias';alias.symlink_to(shots,target_is_directory=True)
    def call(operation,path='',ok=True):
        request=f'<screenshots><root path="{shots}"/><root path="{alias}"/></screenshots>'
        result=subprocess.run([str(service),'--operation',operation,'--path',str(path)],input=request,text=True,capture_output=True)
        assert (result.returncode==0)==ok,result.stdout+result.stderr
        return ET.fromstring(result.stdout)
    one=shots/'one.png';one.write_bytes(b'png');(shots/'one.png.identity').write_text('association')
    two=shots/'two.PNG';two.write_bytes(b'png');(shots/'two.PNG.identity').write_text('association')
    (shots/'linked.png').symlink_to(outside);(shots/'keep.txt').write_text('keep');(shots/'.hidden.png').write_text('keep')
    assert call('screenshots-delete',one).get('removed')=='1'
    assert not one.exists() and not (shots/'one.png.identity').exists() and two.exists()
    call('screenshots-delete',outside,False);assert outside.read_bytes()==b'keep'
    for i in range(520):(shots/f'extra-{i}.png').write_bytes(b'png')
    assert call('screenshots-delete-all').get('removed')=='521'
    assert not two.exists() and not (shots/'two.PNG.identity').exists()
    assert (shots/'linked.png').is_symlink() and outside.exists() and (shots/'keep.txt').exists() and (shots/'.hidden.png').exists()
    history=root/'activity.xml';rom=root/'game.nes';rom.write_bytes(b'ROM');save=root/'game.srm';save.write_bytes(b'save')
    history.write_text(f'<activity version="1"><game system="nes" path="{rom}" launched="10" count="2"/><game system="gb" path="{rom}" launched="9" count="1"/></activity>')
    def recent(op,system=''):
        result=subprocess.run([str(library),'--operation',op,'--activity',str(history),'--system',system,'--rom',str(rom)],text=True,capture_output=True)
        assert result.returncode==0,result.stdout+result.stderr
        return ET.fromstring(result.stdout)
    assert recent('remove-recent','nes').get('removed')=='1'
    remaining=ET.parse(history).getroot();assert len(remaining)==1 and remaining[0].get('system')=='gb'
    assert recent('clear-recent').get('removed')=='1' and len(ET.parse(history).getroot())==0
    assert rom.read_bytes()==b'ROM' and save.read_bytes()==b'save'
print('Single/all screenshots + sidecars, alias dedup, >512 items, symlink confinement and history-only deletion passed')
