#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Package the same ARM64 frontend with distinct NX Redux / NextUI / Stock launchers."""
import argparse,hashlib,json,os,subprocess,zipfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
import re as _re
_h=(ROOT/'brick/src/app.h').read_text()
VERSION=_re.search(r'#define DESK_VERSION "([^"]+)"',_h).group(1)
BUILD=int(_re.search(r'#define DESK_BUILD (\d+)',_h).group(1))
ROMS=[('nxredux','NXRedux','Tools/NXT Retro Desk.pak'),('nextui','NextUI','Tools/tg5040/NXT Retro Desk.pak'),('stock','Stock','Apps/Nxt_Retro_Desk')]
LAUNCH={'nxredux':'pak/launch.sh','nextui':'pak/nextui/launch.sh','stock':'pak/stock/launch.sh'}
SKIP={'build','dist','bin','obj','.git','.gradle','__pycache__','.idea','.kotlin'}
def put(z,path,data,executable=False):
 info=zipfile.ZipInfo(path,(2026,12,6,0,0,0));info.create_system=3;info.compress_type=zipfile.ZIP_DEFLATED;info.external_attr=((0o100755 if executable else 0o100644)<<16);z.writestr(info,data,compresslevel=6)
def add(z,src,path):put(z,path,src.read_bytes(),src.suffix=='.sh' or (os.access(src,os.X_OK) and src.suffix in ('','.py')))
def tree(z,src,path):
 for p in sorted(src.rglob('*')):
  if p.is_file() and not set(p.relative_to(src).parts)&SKIP and p.name not in {'local.properties','.DS_Store','logo-master.png'} and not p.name.endswith(('.jks','.keystore','.p12','.key','.part')):add(z,p,path+'/'+p.relative_to(src).as_posix())
def main():
 ap=argparse.ArgumentParser();ap.add_argument('--tg5040');ap.add_argument('--skip-build',action='store_true');a=ap.parse_args()
 if not a.skip_build:
  env=dict(os.environ);env.update({'TG5040':a.tg5040} if a.tg5040 else {});subprocess.run(['make','-C',str(ROOT/'brick'),'device'],env=env,check=True)
 out=ROOT/'dist';out.mkdir(exist_ok=True)
 for rom,suffix,folder in ROMS:
  name=f'NXT_Retro_Desk_v{VERSION}_{suffix}.zip'
  meta={'name':'NXT Retro Desk','label':'NXT Retro Desk','version':VERSION,'build':BUILD,'rom':rom,'author':'Nguyễn Xuân Thông (Spring Thông)','launch':'launch.sh','icon':'icon.png','icontop':'icon.png','description':'PC / Android / iPhone, thông báo, nhạc, Desk, Google Calendar và OTA.','release_filename':name}
  with zipfile.ZipFile(out/name,'w') as z:
   add(z,ROOT/LAUNCH[rom],folder+'/launch.sh')
   for f in ['session-launch.sh','overlay-setup.sh']:add(z,ROOT/'pak'/f,folder+'/'+f)
   for f in ['nxt-retro-desk','libnxtdesk_osd.so','nxt-desk-ancs']:
    data=(ROOT/'brick/build/tg5040'/f).read_bytes()
    if data[:4]!=b'\x7fELF' or int.from_bytes(data[18:20],'little')!=183:raise ValueError(f+' must be ARM64')
    put(z,folder+'/bin/tg5040/'+f,data,f!='libnxtdesk_osd.so')
   put(z,folder+'/icon.png',(ROOT/'brick/res/branding/icon.png').read_bytes())
   if rom=='stock':meta.update(icon='',name='Nxt_Retro_Desk',label='Nxt_Retro_Desk')
   put(z,folder+'/config.json',json.dumps(meta,ensure_ascii=False,indent=2).encode())
   pak=dict(meta,type='TOOL',platforms=['tg5040']);pak['icon']='icon.png'
   put(z,folder+'/pak.json',json.dumps(pak,ensure_ascii=False,indent=2).encode())
   put(z,folder+'/release.json',json.dumps({'version':VERSION,'build':BUILD,'rom':rom},indent=2).encode())
   tree(z,ROOT/'brick/res',folder+'/res');tree(z,ROOT/'licenses',folder+'/licenses');tree(z,ROOT/'docs',folder+'/docs')
   add(z,ROOT/'LICENSE',folder+'/LICENSE')
   put(z,folder+'/README.txt',f'NXT Retro Desk {VERSION} — {suffix}\nNguyễn Xuân Thông (Spring Thông)\nHướng dẫn: docs/HUONG_DAN_v{VERSION}.md\nCập nhật: Cài đặt → Cập nhật OTA\n'.encode())
   put(z,'Desk/Wallpapers/.keep',b'')
   if rom!='stock':
    put(z,folder.rsplit('/',1)[0]+'/.media/NXT Retro Desk.png',(ROOT/'brick/res/branding/icon.png').read_bytes())
  print(name,(out/name).stat().st_size)
 source=out/f'NXT_Retro_Desk_v{VERSION}_Source.zip'
 with zipfile.ZipFile(source,'w') as z:
  prefix=f'NXT_Retro_Desk_v{VERSION}_Source'
  for name in ['brick','pak','android','pc','docs','licenses','tools','.github','LICENSE','README.md','.gitignore']:
   p=ROOT/name
   if p.is_dir():tree(z,p,prefix+'/'+name)
   elif p.exists():add(z,p,prefix+'/'+name)
 print(source.name,source.stat().st_size)
if __name__=='__main__':main()
