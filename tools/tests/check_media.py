#!/usr/bin/env python3
"""Remote media requests from actual Brick UI, both companions, including ack/state."""
import json,os,socket,subprocess,tempfile,time
from pathlib import Path
ROOT=Path(__file__).resolve().parents[2]
def wait(p):
 for _ in range(500):
  if p.exists():return json.loads(p.read_text())
  time.sleep(.02)
 raise AssertionError(str(p))
for source,role in [(1,'pc'),(2,'android')]:
 with tempfile.TemporaryDirectory(prefix='desk-media-') as d:
  b=Path(d);(b/'data').mkdir();(b/'run').mkdir();start=b/'start.json';after=b/'after.json'
  env=dict(os.environ,NXT_DESK_RES=str(ROOT/'brick/res'),NXT_DESK_DATA=str(b/'data'),NXT_DESK_RUN=str(b/'run'),NXT_DESK_OFFLINE='1',NXT_SCRIPT=f'R:1450 M:{source} E:{start} W:1500 K:r1 K:r1 K:a K:right K:left K:up K:down W:600 E:{after} Q')
  with (b/'log').open('w') as log:
   p=subprocess.Popen([str(ROOT/'brick/build/host/nxt-retro-desk')],env=env,stdout=log,stderr=log)
   try:
    info=wait(start);s=socket.create_connection(('127.0.0.1',47800));s.settimeout(8);f=s.makefile('rb')
    def send(j):s.sendall((json.dumps(j)+'\n').encode())
    send({'t':'hello','role':role,'name':'Media test','code':info['pair_code']});assert json.loads(f.readline())['t']=='welcome'
    def state(v=40,st=1):send({'t':'media','title':'Remote song','artist':'Artist','state':st,'vol':v,'dur':300000})
    state();actions=[]
    while len(actions)<5:
     j=json.loads(f.readline())
     if j.get('t')!='media':continue
     actions.append(j);send({'t':'media_ack','op':j['op'],'ok':True});state(j['v'] if j['op']=='vol' else 40,2)
    assert [a['op'] for a in actions]==['toggle','next','prev','vol','vol'],actions
    assert actions[-2]['step']==5 and actions[-1]['step']==-5,actions
    final=wait(after);assert final['media_state']==2,final
    p.wait(timeout=10);assert p.returncode==0
    print(role+': play/pause, next, previous, volume up/down and device confirmation passed')
   finally:
    if p.poll() is None:p.terminate();p.wait(timeout=5)
