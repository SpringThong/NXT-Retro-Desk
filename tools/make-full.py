#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Build deterministic, directly extractable Full bundles from verified assets."""
from pathlib import Path
import sys,zipfile,hashlib
out=Path(sys.argv[1]);version='2.0'
def put(z,name,data,mode=0o100644):
 info=zipfile.ZipInfo(name,(2026,12,6,0,0,0));info.create_system=3;info.external_attr=mode<<16;info.compress_type=zipfile.ZIP_STORED;z.writestr(info,data)
with zipfile.ZipFile(out/f'NXT_Retro_Desk_v{version}_Source.zip') as source:
 guide=source.read(f'NXT_Retro_Desk_v{version}_Source/docs/HUONG_DAN_v{version}.md')
 cpu=source.read(f'NXT_Retro_Desk_v{version}_Source/pc/installer/Cai_Bo_Doc_CPU_FPS.cmd')
 cert=source.read(f'NXT_Retro_Desk_v{version}_Source/docs/APK_CERTIFICATE.txt')
for rom in ['NXRedux','NextUI','Stock']:
 path=out/f'NXT_Retro_Desk_v{version}_Full_{rom}.zip'
 with zipfile.ZipFile(path,'w') as z:
  with zipfile.ZipFile(out/f'NXT_Retro_Desk_v{version}_{rom}.zip') as brick:
   for info in brick.infolist():put(z,info.filename,brick.read(info),(info.external_attr>>16) or 0o100644)
  for name,arc in [(f'NXT_Desk_PC_v{version}.exe','PC/NXT Desk.exe'),(f'NXT_Desk_Android_v{version}.apk',f'Android/NXT_Desk_Android_v{version}.apk'),(f'NXT_Retro_Desk_v{version}_Source.zip',f'Source/NXT_Retro_Desk_v{version}_Source.zip')]:put(z,arc,(out/name).read_bytes())
  put(z,'PC/Cai_Bo_Doc_CPU_FPS.cmd',cpu);put(z,'APK_CERTIFICATE.txt',cert);put(z,f'HUONG_DAN_v{version}.md',guide)
 print(path.name,path.stat().st_size,hashlib.sha256(path.read_bytes()).hexdigest())
