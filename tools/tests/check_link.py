#!/usr/bin/env python3
"""Exercise the actual host executable's pairing, GPS and asset protocol over TCP."""
import base64, hashlib, json, os, random, socket, struct, subprocess, sys, tempfile, time, zlib
from pathlib import Path
ROOT=Path(__file__).resolve().parents[2]
def png_noise(seed):
 r=random.Random(seed);raw=b''.join(b'\0'+r.randbytes(128*3) for _ in range(128))
 def chunk(name,data):return struct.pack('>I',len(data))+name+data+struct.pack('>I',zlib.crc32(name+data)&0xffffffff)
 return b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>IIBBBBB',128,128,8,2,0,0,0))+chunk(b'IDAT',zlib.compress(raw))+chunk(b'IEND',b'')
def send(s,o):s.sendall(json.dumps(o,ensure_ascii=False).encode()+b'\n')
def read(f):return json.loads(f.readline())
def wait_json(p,timeout=35):
 start=time.monotonic()
 while time.monotonic()-start<timeout:
  try:return json.loads(p.read_text())
  except (FileNotFoundError,json.JSONDecodeError):time.sleep(.05)
 raise AssertionError('No host state: '+str(p))
with tempfile.TemporaryDirectory(prefix='desk-protocol-') as d:
 b=Path(d);(b/'data').mkdir();(b/'run').mkdir()
 snapshots=[b/f'state{i}.json' for i in range(5)]
 script=f'R:1450 K:b M:1 E:{snapshots[0]} W:1500 E:{snapshots[1]} W:1500 E:{snapshots[2]} W:1500 E:{snapshots[3]} K:right K:a K:a E:{snapshots[4]} W:1000 K:a W:1000 Q'
 env=dict(os.environ,NXT_DESK_RES=str(ROOT/'brick/res'),NXT_DESK_DATA=str(b/'data'),NXT_DESK_RUN=str(b/'run'),NXT_DESK_OFFLINE='1',NXT_SCRIPT=script)
 with (b/'host.log').open('w') as log:
  proc=subprocess.Popen([str(ROOT/'brick/build/host/nxt-retro-desk')],env=env,stdout=log,stderr=subprocess.STDOUT)
  try:
   state=wait_json(snapshots[0]);pc=socket.create_connection(('127.0.0.1',47800),timeout=10);pc.settimeout(10);pc.setsockopt(socket.IPPROTO_TCP,socket.TCP_NODELAY,1);pf=pc.makefile('rb')
   send(pc,{'t':'hello','role':'pc','name':'Protocol PC','code':state['pair_code']});welcome=read(pf);assert welcome['t']=='welcome'
   # Artwork exceeds the old 64K line buffer, and arrives after the media reference.
   data=png_noise(1);art=hashlib.sha256(data).hexdigest();assert len(base64.b64encode(data))>65536
   send(pc,{'t':'media','title':'Actual art test','artist':'Protocol','art':art,'state':1})
   send(pc,{'t':'asset','id':art,'kind':'cover','data':base64.b64encode(data).decode()})
   ping=876543210123456;start=time.monotonic();send(pc,{'t':'ping','seq':ping})
   while True:
    pong=read(pf)
    if pong.get('t')=='pong':break
   assert pong['seq']==ping,'Stopwatch timestamp lost precision'
   rtt=(time.monotonic()-start)*1000
   send(pc,{'t':'notif','src':'pc','id':'pc-desktop','app':'Messenger','from':'PC test','text':'Icon origin test','icon':art,'reply':False})
   state=wait_json(snapshots[1]);assert state['cover'] and state['title']=='Actual art test',state
   phone=socket.create_connection(('127.0.0.1',47800),timeout=10);phone.settimeout(12);phone.setsockopt(socket.IPPROTO_TCP,socket.TCP_NODELAY,1);af=phone.makefile('rb')
   send(phone,{'t':'hello','role':'android','name':'Protocol Android','code':state['pair_code']});assert read(af)['t']=='welcome'
   icon_data=png_noise(2);icon=hashlib.sha256(icon_data).hexdigest()
   send(phone,{'t':'asset','id':icon,'kind':'icon','data':base64.b64encode(icon_data).decode()})
   long_id='0|com.zing.zalo|'+('long-notification-tag-'*12)+'"\\exact'
   send(phone,{'t':'notif','app':'Zalo','from':'Test','text':'Long ID round trip','id':long_id,'reply':True,'icon':icon})
   stamp=int(time.time());loc={'t':'loc','lat':10.77891,'lon':106.69231,'name':'Đường Nguyễn Đình Chiểu, Quận 3, TP.HCM','accuracy':8,'at':stamp}
   send(phone,loc);send(phone,dict(loc,lat=0,at=stamp-100,name='Old fix'));send(phone,dict(loc,lat=123,name='Invalid fix'))
   # Reject an asset path rather than creating a file outside the asset directory.
   send(phone,{'t':'asset','id':'../outside','kind':'icon','data':base64.b64encode(icon_data).decode()})
   state=wait_json(snapshots[2]);assert abs(state['lat']-loc['lat'])<.00001 and state['location']==loc['name'],state
   n=next(n for n in state['notifs'] if n['id']==long_id);assert n['has_icon'],n
   assert next(n for n in state['notifs'] if n['id']=='pc-desktop')['has_icon']
   wait_json(snapshots[4]);send(phone,{"t":"notif","app":"Messenger","from":"Other recipient","text":"Arrived while composing","id":"new-arrival","reply":True})
   while True:
    action=read(af)
    if action.get('t')=='reply':break
   assert action['id']==long_id,'Reply ID was truncated or not escaped'
   assert action['text'].startswith('Mình đang chơi game')
   send(phone,{'t':'reply_ack','id':long_id,'ok':True});proc.wait(timeout=20);assert proc.returncode==0
   print(json.dumps({'pairing':'passed','large_artwork_line_bytes':len(base64.b64encode(data)),'cover_decode':'passed','application_icon':'passed','PC_notification_icon_origin':'passed','exact_long_reply_id':'passed','recipient_pinned_during_new_notification':'passed','gps_new_fix_and_stale_rejection':'passed','ping_timestamp_precision':'passed','loopback_rtt_ms':round(rtt,2),'hardware_test':False},ensure_ascii=False,indent=2))
  finally:
   if proc.poll() is None:proc.terminate();proc.wait(timeout=10)
