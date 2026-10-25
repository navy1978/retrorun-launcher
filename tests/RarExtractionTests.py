"""Use tiny upstream synthetic RAR fixtures through the actual OS service."""
import binascii,pathlib,tempfile,subprocess,sys,xml.etree.ElementTree as ET
service=pathlib.Path(sys.argv[1]);fixtures=pathlib.Path(__file__).parent/'fixtures/archives'
with tempfile.TemporaryDirectory(prefix='rr-rar-') as tmp:
 root=pathlib.Path(tmp)
 for file in fixtures.glob('*.rar.uu'):
  data=b''.join(binascii.a2b_uu(line) for line in file.read_bytes().splitlines()[1:] if line not in [b'`',b'end',b''])
  name=file.name[:-3];(root/name).write_bytes(data);target=name[:-4]
  p=subprocess.run([str(service),'--operation','files-extract','--root',str(root),'--path',name,'--destination',target],capture_output=True,text=True,timeout=20)
  xml='\n'.join(line for line in p.stdout.splitlines() if not line.startswith('RETRORUN_PROGRESS '));reply=ET.fromstring(xml)
  if 'encrypted' in name:assert p.returncode and reply.get('error') and not (root/target).exists(),p.stdout
  else:
   assert p.returncode==0 and not reply.get('error'),(name,p.stdout)
   output=next(p for p in (root/target).rglob('*') if p.is_file())
   if 'rar5' in name:assert output.name=='test.bin' and output.stat().st_size==1200
   else:assert output.name=='lowdist-reset.bin' and output.read_bytes()[:8]==bytes(range(8))
print('RAR3/RAR5 compressed extraction and encrypted refusal passed')
