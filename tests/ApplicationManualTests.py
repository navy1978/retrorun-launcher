"""640x480 real manual action/page rendering/settings and mocked first-use consent."""
import os,sys,tempfile,subprocess,shutil,struct,xml.etree.ElementTree as ET
from pathlib import Path
launcher,probe,service=map(Path,sys.argv[1:])
def make_pdf(path):
    streams=[b'1 0 0 rg 0 0 300 400 re f',b'0 0 1 rg 0 0 300 400 re f 0 1 0 rg 100 100 100 200 re f']
    objects=[b'<< /Type /Catalog /Pages 2 0 R >>',b'<< /Type /Pages /Kids [3 0 R 4 0 R] /Count 2 >>']
    objects += [f'<< /Type /Page /Parent 2 0 R /MediaBox [0 0 300 400] /Contents {n} 0 R /Resources << >> >>'.encode() for n in (5,6)]
    objects += [f'<< /Length {len(s)} >>\nstream\n'.encode()+s+b'\nendstream' for s in streams]
    data=b'%PDF-1.4\n';offsets=[0]
    for i,obj in enumerate(objects,1):offsets.append(len(data));data+=str(i).encode()+b' 0 obj\n'+obj+b'\nendobj\n'
    start=len(data);data+=f'xref\n0 {len(objects)+1}\n0000000000 65535 f \n'.encode()+b''.join(f'{p:010} 00000 n \n'.encode() for p in offsets[1:])+f'trailer\n<< /Size {len(objects)+1} /Root 1 0 R >>\nstartxref\n{start}\n%%EOF\n'.encode();path.write_bytes(data)
with tempfile.TemporaryDirectory(prefix='rr-manual-ui-') as tmp:
    root=Path(tmp);binary=root/'retrorun-launcher';shutil.copy2(launcher,binary);helper=root/'retrorun-system-service';shutil.copy2(service,helper)
    (root/'resources').symlink_to(launcher.parent/'resources',target_is_directory=True);roms=root/'roms';roms.mkdir();(roms/'Owned.gb').write_bytes(b'owned fixture');make_pdf(roms/'Owned.pdf')
    config=root/'systems.xml';config.write_text('<systemList><system><name>gb</name><path>'+str(roms)+'</path><extension>.gb</extension><command>/bin/true %ROM%</command></system></systemList>')
    settings=root/'launcher.xml';settings.write_text('<launcher><sleepMinutes>0</sleepMinutes><uiSounds>false</uiSounds><systemAnimations>false</systemAnimations><uiAnimations>false</uiAnimations><manualsOnline>false</manualsOnline></launcher>')
    script=root/'steps';env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_RENDER_DRIVER='software',SDL_AUDIODRIVER='dummy',LD_PRELOAD=str(probe),RETRORUN_UI_SCRIPT=str(script),XDG_CACHE_HOME=str(root/'cache'),RETRORUN_FORBID_SYSTEM_ACTIONS=str(root/'power'))
    def run(commands):
        script.write_text('\n'.join('SCREEN '+str(root/c[7:]) if c.startswith('SCREEN ') else c for c in commands)+'\n')
        result=subprocess.run([str(binary),str(config)],env=env,capture_output=True,text=True,timeout=45)
        assert result.returncode==0,(result.stdout,result.stderr)
        assert not (root/'power').exists()
    def centre(path):
        b=path.read_bytes();offset=struct.unpack_from('<I',b,10)[0];w,h=struct.unpack_from('<ii',b,18);return tuple(b[offset+(abs(h)-1-240)*w*4+320*4:][:3][::-1])
    run(['Return','f','Up','Return','SCREEN page1.bmp','PageDown','SCREEN page2.bmp','PAD a','SCREEN zoomed.bmp','PAD b','SCREEN exit-question.bmp','PAD a','SCREEN cancelled-exit.bmp','PAD dpdown','PAD dpright','SCREEN panned.bmp','PAD a','SCREEN zoom2.bmp','PAD a','SCREEN maximum.bmp','PAD b','PAD a','SCREEN cancelled-zoom2.bmp','PAD x','SCREEN zoom-down1.bmp','PAD x','SCREEN fitted-again.bmp','PAD x','SCREEN minimum.bmp','PAD a','PAD dpright','SCREEN single-right.bmp','HOLD Right','WAIT','WAIT','RELEASE Right','SCREEN held-right.bmp','HOLD Left','WAIT','WAIT','RELEASE Left','SCREEN held-left.bmp','PAD x','PAD b','Left','PAD a','Escape','Left','Return','Up','Up','Return','SCREEN preferences.bmp','Return','Down','Return','Down','Down','Return','Down','Down','Down','Return','SCREEN notice-view.bmp','Escape'])
    # Compare the whole page area: a flat-colour fixture would hide zoom in
    # its centre pixel, so require changed bounds and exact fit restoration.
    def page_area(path):
        data=path.read_bytes();offset=struct.unpack_from('<I',data,10)[0];w,h=struct.unpack_from('<ii',data,18)
        return b''.join(data[offset+(abs(h)-1-y)*w*4:offset+(abs(h)-1-y)*w*4+w*4] for y in range(80,420))
    if Path('/usr/bin/pdftoppm').exists():
        assert page_area(root/'page2.bmp')!=page_area(root/'zoomed.bmp'),'Controller A did not zoom'
        def similar(first,second):
            return sum(any(abs(a-b)>8 for a,b in zip(first[i:i+3],second[i:i+3])) for i in range(0,len(first),4))<len(first)//400
        assert similar(page_area(root/'page2.bmp'),page_area(root/'fitted-again.bmp')),'Zoom cycle did not restore fit'
        assert page_area(root/'zoom2.bmp')!=page_area(root/'panned.bmp'),'Second zoom level did not enlarge the page'
        assert page_area(root/'zoom2.bmp')==page_area(root/'cancelled-zoom2.bmp'),'Cancel lost second zoom level'
        assert similar(page_area(root/'panned.bmp'),page_area(root/'zoom-down1.bmp')),'Zoom out did not retain the reading position'
        assert page_area(root/'single-right.bmp')!=page_area(root/'held-right.bmp'),'Held Right did not keep panning'
        assert page_area(root/'held-right.bmp')!=page_area(root/'held-left.bmp'),'Held Left did not keep panning'
        assert page_area(root/'maximum.bmp')==page_area(root/'zoom2.bmp'),'Zoom wrapped past 2x'
        assert page_area(root/'minimum.bmp')==page_area(root/'fitted-again.bmp'),'Zoom wrapped below fit'
        bitmap=next(path for path in (root/'manuals/pages').glob('*2048*') if path.suffix in ('.png','.bmp')).read_bytes()
        dimensions=struct.unpack_from('<ii',bitmap,18) if bitmap.startswith(b'BM') else struct.unpack_from('>II',bitmap,16)
        assert max(map(abs,dimensions))==2048,'High zoom only stretched the low-resolution bitmap'
        assert page_area(root/'zoomed.bmp')==page_area(root/'cancelled-exit.bmp'),'Cancel exit lost page/zoom state'
        assert page_area(root/'zoomed.bmp')!=page_area(root/'panned.bmp'),'Controller D-pad did not pan zoomed page'
    prefs=ET.parse(settings).getroot();assert prefs.findtext('manualsOnline')=='true' and prefs.findtext('manualsPreferredLanguage')=='it'
    assert prefs.findtext('manualsLegalNoticeVersion','0')=='0','Viewing notice accepted it'
    if Path('/usr/bin/pdftoppm').exists():assert centre(root/'page1.bmp')!=centre(root/'page2.bmp'),'Page changes reused the old cached image'
    # No live API credentials/calls: the service boundary simulates an available
    # online manual requiring first-download consent.
    helper.write_text('''#!/usr/bin/python3
import sys,xml.etree.ElementTree as ET
args=dict(zip(sys.argv[1::2],sys.argv[2::2]))
xml=ET.parse(args['--preferences']).getroot()
print('<systemResult status="'+('not-found' if xml.findtext('manualsLegalNoticeVersion','0')=='1' else 'notice')+'"/>')
''');helper.chmod(0o700)
    run(['Return','f','Up','Return','SCREEN consent.bmp','Return'])
    assert ET.parse(settings).getroot().findtext('manualsLegalNoticeVersion','0')=='0','Cancel accepted online notice'
    run(['Return','f','Up','Return','Left','Return','SCREEN consent-result.bmp'])
    assert ET.parse(settings).getroot().findtext('manualsLegalNoticeVersion')=='1','Continue failed to persist notice version'
    if os.environ.get('RETRORUN_PREVIEW_DIR'):
        output=Path(os.environ['RETRORUN_PREVIEW_DIR']);output.mkdir(parents=True,exist_ok=True)
        for path in root.glob('*.bmp'):shutil.copy2(path,output/('manual-'+path.name))
print('Manual game action, real page changes/zoom/back, preferences, optional notice and versioned consent passed at 640x480')
