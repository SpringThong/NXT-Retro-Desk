#!/usr/bin/env python3
"""Rapid volume requests preserve the committed cover/scene; visualizer stays visible."""
import json,os,socket,subprocess,tempfile,time
from pathlib import Path
import numpy as np
from PIL import Image
ROOT=Path(__file__).resolve().parents[2]
OUT=Path(os.environ.get('DESK_TEST_OUT',tempfile.mkdtemp(prefix='desk-volume-result-'))).resolve();OUT.mkdir(parents=True,exist_ok=True)
def wait(p):
 for _ in range(500):
  try:return json.loads(p.read_text())
  except (FileNotFoundError,json.JSONDecodeError):time.sleep(.02)
 raise AssertionError(str(p))
with tempfile.TemporaryDirectory(prefix='desk-volume-') as d:
 b=Path(d);(b/'data').mkdir();(b/'run').mkdir()
 script=f'J:1500 M:1 V:3,2 E:{b}/boot.json W:1500 J:4500 '
 for i in range(10):script+=f'K:{"up" if i%2==0 else "down"} S:{OUT}/frame{i:02}.png '
 script+=f'P:20 E:{b}/end.json W:400 Q'
 env=dict(os.environ,NXT_DESK_RES=str(ROOT/'brick/res'),NXT_DESK_DATA=str(b/'data'),NXT_DESK_RUN=str(b/'run'),NXT_DESK_OFFLINE='1',NXT_SCRIPT=script)
 with (OUT/'volume.log').open('w') as log:
  p=subprocess.Popen([str(ROOT/'brick/build/host/nxt-retro-desk')],env=env,stdout=log,stderr=log)
  try:
   info=wait(b/'boot.json');s=socket.create_connection(('127.0.0.1',47800));s.settimeout(10);f=s.makefile('rb')
   def send(j):s.sendall((json.dumps(j)+'\n').encode())
   send({'t':'hello','role':'pc','name':'Rapid volume','code':info['pair_code']});assert json.loads(f.readline())['t']=='welcome'
   volume=40;seq=0
   def state():
    global seq
    seq+=1;send({'t':'spectrum','seq':seq,'bands':[.45]*28});send({'t':'media','media_seq':seq,'title':'Stable album title','artist':'Volume test','state':1,'vol':volume,'dur':300000})
   state();commands=[]
   while len(commands)<10:
    j=json.loads(f.readline())
    if j.get('t')!='media':continue
    commands.append(j);assert j['op']=='vol';volume+=j['step'];send({'t':'media_ack','id':j['id'],'ok':True});state()
   assert [j['step'] for j in commands]==[5,-5]*5,commands
   assert len({j['id'] for j in commands})==10
   p.wait(timeout=30);assert p.returncode==0,(OUT/'volume.log').read_text()
   frames=[np.array(Image.open(OUT/f'frame{i:02}.png').convert('RGB'))for i in range(10)]
   # Cover is static, far from the changing volume value and GPU visualizer.
   cover=[f[275:500,65:360]for f in frames]
   assert all(np.array_equal(cover[0],f)for f in cover[1:]),'Cover/scene flashes during volume refresh'
   counts=[int(np.count_nonzero((a[560:622,450:980,0]>210)&(a[560:622,450:980,1]<145)&(a[560:622,450:980,2]<145)))for a in frames]
   assert min(counts)>100,'Visualizer disappears during volume changes'
   result={'visualizer_visible_in_all_ten_frames':'passed','ordered_volume_steps':'passed','unique_command_ids':'passed','static_cover_across_ten_volume_frames':'passed','physical_screen_test':False}
   print(json.dumps(result,indent=2))
  finally:
   if p.poll() is None:p.terminate();p.wait(timeout=5)
