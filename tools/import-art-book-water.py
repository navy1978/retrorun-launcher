#!/usr/bin/env python3
"""Import an explicit native subset; never evaluate ES XML or fetch assets."""
import argparse,pathlib,subprocess,shutil,tempfile,json,hashlib,xml.etree.ElementTree as ET
p=argparse.ArgumentParser();p.add_argument('--source',type=pathlib.Path,required=True);p.add_argument('--systems',type=pathlib.Path,required=True);p.add_argument('--output',type=pathlib.Path,required=True);p.add_argument('--raster',type=pathlib.Path,required=True);a=p.parse_args()
source=a.source.resolve();output=a.output.resolve()
if output.exists():raise SystemExit('Output already exists; choose a new theme directory')
if not (source/'LICENSE.md').is_file() or not (source/'CREDITS.md').is_file():raise SystemExit('Theme license/credits missing')
if not (source/'assets/fonts/Oxygen-Regular.ttf').is_file():raise SystemExit('Expected Art Book Water font missing')
output.parent.mkdir(parents=True,exist_ok=True);work=pathlib.Path(tempfile.mkdtemp(prefix='.art-book-import-',dir=output.parent));files={};report=[]
def imported(file):files[file.relative_to(source).as_posix()]=hashlib.sha256(file.read_bytes()).hexdigest()
try:
 for name in ['LICENSE.md','CREDITS.md']:
  shutil.copy2(source/name,work/name);imported(source/name)
 (work/'fonts').mkdir();shutil.copy2(source/'assets/fonts/Oxygen-Regular.ttf',work/'fonts/main.ttf');shutil.copy2(source/'assets/fonts/OFL.txt',work/'fonts/OFL.txt')
 imported(source/'assets/fonts/Oxygen-Regular.ttf');imported(source/'assets/fonts/OFL.txt')
 (work/'icons/systems').mkdir(parents=True)
 for system in ET.parse(a.systems).getroot().findall('system'):
  system_id=system.findtext('name','');theme_id=system.findtext('theme',system_id)
  if not system_id or any(c not in 'abcdefghijklmnopqrstuvwxyz0123456789_-' for c in system_id+theme_id):raise ValueError('Invalid configured system identifier')
  original=source/'assets/logos'/(theme_id+'.svg');target=work/'icons/systems'/(system_id+'.png')
  if original.is_file():
   subprocess.run([str(a.raster.resolve()),str(original),str(target),'1024','192'],check=True);imported(original);report.append({'system':system_id,'asset':target.relative_to(work).as_posix()})
  else:report.append({'system':system_id,'fallback':'default theme'})
 theme=ET.Element('theme',version='1',name='Art Book Water (Native)');ET.SubElement(theme,'typography',font='fonts/main.ttf',menu='20',secondary='17',heading='24',footer='14',log='16')
 ET.SubElement(theme,'layout',contentInset='0.08333333',rowScale='1',padding='12',rowGap='3')
 ET.ElementTree(theme).write(work/'theme.xml',encoding='utf-8',xml_declaration=True)
 try:commit=subprocess.check_output(['git','-C',str(source),'rev-parse','HEAD'],text=True,stderr=subprocess.DEVNULL).strip()
 except subprocess.CalledProcessError:commit=None
 (work/'IMPORT.json').write_text(json.dumps({'source':'https://github.com/navy1978/es-theme-art-book-water','commit':commit,'files_sha256':files,'systems':report,'conversion':'SVG to alpha PNG, aspect fit; native subset, no ES layout/shader execution'},indent=2)+'\n')
 work.rename(output);print(str(output))
except BaseException:
 shutil.rmtree(work);raise
