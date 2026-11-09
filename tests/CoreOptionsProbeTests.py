"""Exercise the metadata-only ABI probe using a core that aborts on init/load."""
from pathlib import Path
import os
import signal
import subprocess
import sys
import tempfile
import xml.etree.ElementTree as ET

probe,core=sys.argv[1:]
with tempfile.TemporaryDirectory(prefix='core-options-probe-') as temporary:
    output=Path(temporary)/'options.xml'
    result=subprocess.run([probe,core,str(output)],capture_output=True,timeout=5)
    assert result.returncode==0,(result.stdout,result.stderr)
    root=ET.parse(output).getroot()
    assert root.get('core')==Path(core).name
    assert root.get('bytes')==str(Path(core).stat().st_size)
    option=root.find('option')
    assert option.get('default')=='accurate'
    assert option.get('description')=='Test only'
    assert [item.get('id') for item in option.findall('value')]==['fast','accurate']
    output.unlink()
    result=subprocess.run([probe,core,str(output)],env=dict(os.environ,RETRORUN_PROBE_OPTIONS_V2='1'),capture_output=True,timeout=5)
    assert result.returncode==0,(result.stdout,result.stderr)
    assert ET.parse(output).getroot().find('option').get('category')=='Picture'
    output.unlink()
    init_only=dict(os.environ,RETRORUN_PROBE_TEST_INIT='1')
    result=subprocess.run([probe,core,str(output)],env=init_only,capture_output=True,timeout=5)
    assert result.returncode==1 and not output.exists(),result
    result=subprocess.run([probe,core,str(output),'--init-only'],env=init_only,capture_output=True,timeout=5)
    assert result.returncode==0,(result.stdout,result.stderr)
    assert ET.parse(output).getroot().get('capture')=='init-only'
    assert sorted(Path(temporary).iterdir())==[output]
    output.unlink()
    content=Path(temporary)/'original.fixture'
    content.write_bytes(b'test')
    delayed=dict(os.environ,RETRORUN_PROBE_TEST_CONTENT='1')
    result=subprocess.run([probe,core,str(output)],env=delayed,capture_output=True,timeout=5)
    assert result.returncode==1 and not output.exists(),result
    result=subprocess.run([probe,core,str(output),'--test-content',str(content)],env=delayed,capture_output=True,timeout=5)
    assert result.returncode==0,(result.stdout,result.stderr)
    assert ET.parse(output).getroot().get('capture')=='test-content'
    assert content.read_bytes()==b'test'
    assert sorted(path.name for path in Path(temporary).iterdir())==['options.xml','original.fixture']
    output.unlink()
    result=subprocess.run([probe,core,str(output),'--test-content',str(Path(temporary)/'missing')],env=delayed,capture_output=True,timeout=5)
    assert result.returncode==1 and not output.exists(),result
    generator=Path(__file__).resolve().parents[1]/'tools/make-nes-options-fixture.py'
    nes=Path(temporary)/'original.nes'
    subprocess.run([sys.executable,str(generator),str(nes)],check=True,capture_output=True)
    original=nes.read_bytes()
    assert len(original)==16+16384+8192 and original[:6]==b'NES\x1a\x01\x01'
    assert original[6:16]==bytes(10)  # mapper 0, no battery or external BIOS
    assert original[16+16384-6:16+16384]==bytes([2,128,0,128,2,128])
    result=subprocess.run([sys.executable,str(generator),str(nes)],capture_output=True)
    assert result.returncode!=0 and nes.read_bytes()==original
    result=subprocess.run([probe,core,str(output)],env=dict(os.environ,RETRORUN_PROBE_TEST_HANG='1'),capture_output=True,timeout=5)
    assert result.returncode==-signal.SIGALRM and not output.exists(),result
print('Default capture avoids init/content; explicit isolated content lifecycle and deadline verified')
