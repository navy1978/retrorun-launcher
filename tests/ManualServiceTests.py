"""Local/cache/no-credentials paths and real bounded optional PDF adapter."""
import os,sys,tempfile,subprocess,xml.etree.ElementTree as ET,stat
from pathlib import Path
service=Path(sys.argv[1])
def pdf(path):
    objects=[b'<< /Type /Catalog /Pages 2 0 R >>',b'<< /Type /Pages /Kids [3 0 R] /Count 1 >>',b'<< /Type /Page /Parent 2 0 R /MediaBox [0 0 300 400] /Contents 4 0 R /Resources << >> >>',b'<< /Length 0 >>\nstream\n\nendstream']
    data=b'%PDF-1.4\n';offsets=[0]
    for i,obj in enumerate(objects,1):offsets.append(len(data));data+=str(i).encode()+b' 0 obj\n'+obj+b'\nendobj\n'
    start=len(data);data+=b'xref\n0 5\n0000000000 65535 f \n'+b''.join(f'{p:010} 00000 n \n'.encode() for p in offsets[1:])+b'trailer\n<< /Size 5 /Root 1 0 R >>\nstartxref\n'+str(start).encode()+b'\n%%EOF\n';path.write_bytes(data)
with tempfile.TemporaryDirectory(prefix='rr-manual-service-') as tmp:
    root=Path(tmp);rom=root/'owned.gb';rom.write_bytes(b'owned fixture');cache=root/'cache';settings=root/'launcher.xml'
    def call(op,secret=None,**kwargs):
        args=[str(service),'--operation',op,'--preferences',str(settings),'--cache',str(cache)]
        for k,v in kwargs.items():args+=['--'+k.replace('_','-'),str(v)]
        run=subprocess.run(args,input=secret,capture_output=True,text=True,timeout=30)
        assert 'devpassword=' not in run.stderr and 'sspassword=' not in run.stderr
        return ET.fromstring(run.stdout)
    status=call('manual-status');assert status.get('account')=='false'
    settings.write_text('<launcher><manualsOnline>false</manualsOnline></launcher>')
    args=dict(path=rom,root=root,system='gb',game='Owned')
    assert call('manual-find',**args).get('status')=='disabled'
    stored=call('manual-account',enabled='true',secret='<account username="fixture-user" password="fixture-password"/>')
    assert stored.get('account')=='true'
    account=root/'screenscraper-account.xml';assert stat.S_IMODE(account.stat().st_mode)==0o600
    assert call('manual-status').get('account')=='true'
    assert call('manual-account',enabled='false').get('account')=='false' and not account.exists()
    manual=root/'owned.pdf';pdf(manual)
    found=call('manual-find',**args);assert found.get('status')=='ready' and found.get('provider')=='Local'
    before=manual.read_bytes();assert call('manual-find',**args).get('path')==str(manual) and manual.read_bytes()==before
    page=call('manual-page',path=manual,offset=1)
    if status.get('viewer')=='true':
        assert page.get('status')=='page',ET.tostring(page)
        assert call('manual-page',path=manual,offset=1).get('cached')=='true','Page was rendered again instead of reused'
        assert Path(page.get('image')).read_bytes().startswith((b'\x89PNG',b'BM')) and page.get('pages')=='1'
        assert call('manual-page',path=manual,offset=2).get('error')
        large=call('manual-page',path=manual,offset=1,percent=200)
        assert large.get('scale')=='2' and large.get('status')=='page'
        import struct
        bitmap=Path(large.get('image')).read_bytes()
        dimensions=struct.unpack_from('<ii',bitmap,18) if bitmap.startswith(b'BM') else struct.unpack_from('>II',bitmap,16)
        assert max(map(abs,dimensions))==2048
        assert call('manual-page',path=manual,offset=1,percent=9999).get('error')
    else:assert page.get('error')=='Manual viewer unavailable in this build'
    manual.unlink();settings.write_text('<launcher><manualsOnline>true</manualsOnline></launcher>')
    if status.get('available')=='false':assert call('manual-find',**args).get('status')=='unconfigured'
    assert call('manual-find',path=root/'missing.gb',root=root,system='gb').get('error')
print('Manual service local/online-disabled/missing/build-credentials and optional real PDF rendering passed')
