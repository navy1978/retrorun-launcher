#!/usr/bin/env python3
"""Build-time only: index an official, source-matched arcade DAT. No game data."""
import argparse,hashlib,json,os,re,xml.etree.ElementTree as E
from pathlib import Path

def compile_dat(dat,core,out,revision,url):
 if dat.stat().st_size>128*1024*1024:raise ValueError('DAT exceeds build limit')
 root=E.parse(dat).getroot()
 if root.tag not in ('datafile','mame'):raise ValueError('Unsupported DAT format')
 index=E.Element('arcadeDat',version='1',core=core.name,coreSha256=hashlib.sha256(core.read_bytes()).hexdigest(),datSha256=hashlib.sha256(dat.read_bytes()).hexdigest(),revision=revision,source=url)
 payload=bytearray();names=set()
 for node in root:
  if node.tag not in ('game','machine'):continue
  name=node.get('name','')
  if not re.fullmatch(r'[A-Za-z0-9_.+-]{1,128}',name) or name in names:raise ValueError('Invalid or duplicate set ID')
  names.add(name)
  if len(names)>50000:raise ValueError('Too many DAT sets')
  game=E.Element('game',name=name,description=(node.findtext('description') or name)[:1024],bios='yes' if node.get('isbios')=='yes' or node.get('runnable')=='no' else 'no')
  for key in ('cloneof','romof'):
   value=node.get(key,'')
   if value:
    if not re.fullmatch(r'[A-Za-z0-9_.+-]{1,128}',value):raise ValueError('Unsafe dependency')
    game.set(key,value)
  for rom in node.findall('rom'):
   E.SubElement(game,'rom',**{key:rom.get(key,'') for key in ('name','merge','size','crc','bios','optional','status')})
  for disk in node.findall('disk'):
   E.SubElement(game,'disk',**{key:disk.get(key,'') for key in ('name','sha1','merge','status','optional')})
  data=E.tostring(game,encoding='utf-8')
  if len(data)>1024*1024:raise ValueError('Set too large')
  E.SubElement(index,'set',name=name,offset=str(len(payload)),bytes=str(len(data)))
  payload.extend(data)
 if not names:raise ValueError('Empty DAT')
 index.set('dataSha256',hashlib.sha256(payload).hexdigest())
 out.mkdir(parents=True,exist_ok=True)
 (out/'records.bin.tmp').write_bytes(payload)
 E.ElementTree(index).write(out/'index.xml.tmp',encoding='utf-8',xml_declaration=True)
 os.replace(out/'records.bin.tmp',out/'records.bin');os.replace(out/'index.xml.tmp',out/'index.xml')
 return len(names)
if __name__=='__main__':
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--dat',type=Path,required=True);p.add_argument('--core',type=Path,required=True);p.add_argument('--out',type=Path,required=True);p.add_argument('--revision',required=True);p.add_argument('--source-url',required=True);a=p.parse_args()
 print(json.dumps({'sets':compile_dat(a.dat,a.core,a.out,a.revision,a.source_url)}))
