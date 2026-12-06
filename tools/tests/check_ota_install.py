#!/usr/bin/env python3
"""Verify the three ROM swaps and rejection paths preserve the existing installation."""
import hashlib,json,os,struct,subprocess,tempfile,zipfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[2]
OUT=Path(os.environ.get('DESK_TEST_OUT',tempfile.mkdtemp())).resolve();OUT.mkdir(exist_ok=True,parents=True)
exe=OUT/'ota-installer'
subprocess.run(['gcc','-O2','-DOTA_INSTALL_TEST',str(ROOT/'brick/src/update_install.c'),'-o',str(exe),'-lcrypto','-lz'],check=True)
count=0
PREFIX={'nxredux':'Tools/','nextui':'Tools/tg5040/','stock':'Apps/'}
for rom in ['nxredux','nextui','stock']:
 for case in ['valid','wrong-sha','wrong-rom','traversal','symlink','duplicate','corrupt','missing-launch']:
  with tempfile.TemporaryDirectory() as tmp:
   root=Path(tmp);name='Nxt_Retro_Desk' if rom=='stock' else 'NXT Retro Desk.pak';live=root/name;live.mkdir();(live/'old.txt').write_text('old app')
   user=root/'userdata';user.mkdir();(user/'paired.json').write_text('{"token":"keep-me"}')
   zpath=root/'update.zip';prefix=PREFIX[rom]+name+'/'
   elf=bytearray(32);elf[:6]=b'\x7fELF\x02\x01';elf[18:20]=struct.pack('<H',183)
   with zipfile.ZipFile(zpath,'w',compression=zipfile.ZIP_DEFLATED) as z:
    if case!='missing-launch':z.writestr(prefix+'launch.sh','#!/bin/sh\nexit 0\n')
    z.writestr(prefix+'bin/tg5040/nxt-retro-desk',elf)
    z.writestr(prefix+'bin/tg5040/nxt-desk-ancs',elf)
    z.writestr(prefix+'release.json',json.dumps({'version':'1.6','rom':('stock' if rom!='stock' else 'nxredux') if case=='wrong-rom' else rom}))
    z.writestr(prefix+'res/new.txt','new resources')
    if case=='traversal':z.writestr(prefix+'../../escape','bad')
    if case=='duplicate':z.writestr(prefix+'res/new.txt','duplicate')
    if case=='symlink':
     info=zipfile.ZipInfo(prefix+'res/link');info.create_system=3;info.external_attr=(0o120777<<16);z.writestr(info,'/etc/passwd')
   if case=='corrupt':
    data=bytearray(zpath.read_bytes());data[45]^=255;zpath.write_bytes(data)
   sha=hashlib.sha256(zpath.read_bytes()).hexdigest();sha='0'*64 if case=='wrong-sha' else sha
   result=subprocess.run([str(exe),str(live),str(zpath),sha,rom],capture_output=True,text=True)
   assert (result.returncode==0)==(case=='valid'),(rom,case,result.stderr)
   assert (user/'paired.json').read_text()=='{"token":"keep-me"}'
   if case=='valid':
    assert (live/'res/new.txt').read_text()=='new resources'
    assert (root/f'.nxt-desk-backup-{rom}'/'old.txt').read_text()=='old app'
    assert os.access(live/'bin/tg5040/nxt-desk-ancs',os.X_OK) and os.access(live/'launch.sh',os.X_OK)
   else:assert (live/'old.txt').read_text()=='old app' and not (live/'res/new.txt').exists()
   assert not (root/'escape').exists()
   count+=1
print(f'{count} OTA install / rejection scenarios passed; three ROMs, SHA, CRC, paths, symlinks, duplicates, incomplete archives and user data preservation.')
