#!/usr/bin/env python3
"""Reject late media snapshots; reconnect with a fresh sequence; preserve a named VoIP call."""
import json,os,socket,subprocess,tempfile,time
from pathlib import Path
ROOT=Path(__file__).resolve().parents[2]
def wait(p):
 for _ in range(500):
  try:return json.loads(p.read_text())
  except (FileNotFoundError,json.JSONDecodeError):time.sleep(.02)
 raise AssertionError(str(p))
with tempfile.TemporaryDirectory(prefix='desk-order-') as d:
 b=Path(d);(b/'data').mkdir();(b/'run').mkdir()
 script=f'J:1500 M:1 V:3,2 E:{b}/boot.json W:1700 E:{b}/first.json W:1400 E:{b}/reconnected.json W:1400 E:{b}/call.json W:1200 E:{b}/ended.json Q'
 env=dict(os.environ,NXT_DESK_RES=str(ROOT/'brick/res'),NXT_DESK_DATA=str(b/'data'),NXT_DESK_RUN=str(b/'run'),NXT_DESK_OFFLINE='1',NXT_SCRIPT=script)
 with (b/'host.log').open('w') as log:
  p=subprocess.Popen([str(ROOT/'brick/build/host/nxt-retro-desk')],env=env,stdout=log,stderr=log)
  try:
   boot=wait(b/'boot.json')
   def connect(role,token=None):
    s=socket.create_connection(('127.0.0.1',47800));s.settimeout(8);f=s.makefile('rb');s.sendall((json.dumps({'t':'hello','name':'Order '+role,'role':role,**({'token':token}if token else {'code':boot['pair_code']})})+'\n').encode());w=json.loads(f.readline());assert w['t']=='welcome',w;return s,f,w['token']
   def send(s,j):s.sendall((json.dumps(j,ensure_ascii=False)+'\n').encode())
   s,f,token=connect('pc');send(s,{'t':'media','media_seq':100,'title':'Latest','state':1,'vol':75});send(s,{'t':'media','media_seq':99,'title':'Stale','state':2,'vol':5})
   a=wait(b/'first.json');assert a['title']=='Latest' and a['volume']==75,a
   s.shutdown(socket.SHUT_RDWR);f.close();s.close();time.sleep(.15)
   s,f,_=connect('pc',token);send(s,{'t':'media','media_seq':1,'title':'After reconnect','state':1,'vol':33})
   a=wait(b/'reconnected.json');assert a['title']=='After reconnect' and a['volume']==33,a
   # Re-open code from persisted initial session state for the second role.
   boot=a;phone,af,_=connect('android')
   send(phone,{'t':'call','id':'cell','app':'Điện thoại','from':'Chưa xác định người gọi'})
   send(phone,{'t':'call','id':'zalo-incoming','app':'Zalo','from':'Minh Anh'})
   send(phone,{'t':'call','id':'cell','app':'Điện thoại','op':'end'})
   send(phone,{'t':'notif','id':'multipart-sms','app':'SMS','from':'Mẹ','text':'Nội dung SMS ghép nhiều phần tiếng Việt'})
   a=wait(b/'call.json');assert a['call_active'] and a['call_app']=='Zalo' and a['call_from']=='Minh Anh' and a['call_id']=='zalo-incoming',a
   assert next(n for n in a['notifs'] if n['id']=='multipart-sms')['text'].endswith('tiếng Việt')
   send(phone,{'t':'call','id':'zalo-incoming','app':'Zalo','op':'end'});assert not wait(b/'ended.json')['call_active']
   p.wait(timeout=10);assert p.returncode==0,(b/'host.log').read_text()
   print('Late media ignored; fresh reconnect sequence; VoIP caller update; unrelated call end ignored; SMS body: passed')
  finally:
   if p.poll() is None:p.terminate();p.wait(timeout=5)
