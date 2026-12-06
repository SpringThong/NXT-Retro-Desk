#!/usr/bin/env python3
"""Actual background/attach lifecycle and NX toast JSON; RSS on host only."""
import base64,hashlib,io,json,os,socket,subprocess,tempfile,time
from pathlib import Path
from PIL import Image
ROOT=Path(__file__).resolve().parents[2]
def wait_file(p,predicate=lambda _:True,timeout=20):
 t=time.monotonic()
 while time.monotonic()-t<timeout:
  if p.exists():
   try:
    v=p.read_text()
    if predicate(v):return v
   except OSError:pass
  time.sleep(.02)
 raise AssertionError(str(p))
def rss(pid):return int(next(x for x in Path(f'/proc/{pid}/status').read_text().splitlines() if x.startswith('VmRSS:')).split()[1])
with tempfile.TemporaryDirectory(prefix='desk-bg-') as tmp:
 b=Path(tmp);[ (b/n).mkdir() for n in ['data','run','osd'] ];(b/'data/settings.json').write_text('{"overlay":1,"loc_v":2}')
 initial=b/'initial.json';after=b/'after.json'
 env=dict(os.environ,NXT_DESK_RES=str(ROOT/'brick/res'),NXT_DESK_DATA=str(b/'data'),NXT_DESK_RUN=str(b/'run'),NXT_DESK_NATIVE_OSD=str(b/'osd'),NXT_DESK_OFFLINE='1',NXT_SCRIPT=f'R:1500 K:b E:{initial} W:1500 K:b K:a W:500 E:{after} W:500 Q')
 with (b/'log').open('w') as log:
  proc=subprocess.Popen([str(ROOT/'brick/build/host/nxt-retro-desk')],env=env,stdout=log,stderr=log)
  try:
   info=json.loads(wait_file(initial));before=rss(proc.pid);s=socket.create_connection(('127.0.0.1',47800));s.settimeout(10);f=s.makefile('rb')
   s.sendall((json.dumps({'t':'hello','role':'pc','name':'Background PC','code':info['pair_code']})+'\n').encode());assert json.loads(f.readline())['t']=='welcome'
   wait_file(b/'run/state',lambda s:s.startswith('HIDDEN'));time.sleep(.2);hidden=rss(proc.pid)
   raw=io.BytesIO();Image.new('RGB',(72,72),(12,240,50)).save(raw,format='PNG');data=raw.getvalue();icon=hashlib.sha256(data).hexdigest()
   s.sendall((json.dumps({'t':'asset','id':icon,'kind':'icon','data':base64.b64encode(data).decode()})+'\n').encode())
   # An app without bundled artwork, so the phone's own icon (green) must be drawn.
   s.sendall((json.dumps({'t':'notif','id':'bg-test','app':'Viber','from':'Thông "test"','text':'Tiếng Việt khi chạy nền','reply':False,'icon':icon},ensure_ascii=False)+'\n').encode())
   toast=json.loads(wait_file(b/'osd/osd_toast_msg'));assert toast['type']=='ui' and toast['duration']==5500 and toast['message']==' '
   im=Image.open(toast['bg']);assert im.size==(toast['w'],toast['h']) and im.mode=='RGBA'
   green=sum(1 for r,g,b,a in im.getdata() if g>180 and r<60 and b<90);assert green>2500,green
   # A delayed Messenger identity must repaint the already visible call OSD.
   s.sendall((json.dumps({'t':'call','op':'ring','id':'mess-call','app':'Messenger','from':'Người gọi trên Messenger','icon':icon},ensure_ascii=False)+'\n').encode())
   call=json.loads(wait_file(b/'osd/osd_toast_msg',lambda v:json.loads(v)['duration']==10000));previous=Path(call['bg']).read_bytes()
   s.sendall((json.dumps({'t':'call','op':'ring','id':'mess-call','app':'Messenger','from':'Thông Nguyễn','icon':icon},ensure_ascii=False)+'\n').encode())
   wait_file(b/'osd/osd_toast_msg',lambda v:Path(json.loads(v)['bg']).read_bytes()!=previous)
   stat=Path(f'/proc/{proc.pid}/stat').read_text().split();cpu0=int(stat[13])+int(stat[14]);t0=time.monotonic();time.sleep(3);stat=Path(f'/proc/{proc.pid}/stat').read_text().split();cpu1=int(stat[13])+int(stat[14]);cpu=(cpu1-cpu0)/os.sysconf('SC_CLK_TCK')/(time.monotonic()-t0)*100
   attach=subprocess.run([str(ROOT/'brick/build/host/nxt-retro-desk'),'--attach'],env=env,timeout=10);assert attach.returncode==0,(attach.returncode,proc.poll(),(b/"log").read_text(),(b/"run/state").read_text())
   state=json.loads(wait_file(after));assert any(n['id']=='bg-test' for n in state['notifs']);assert state['sec']==info['sec'];assert state['call_from']=='Thông Nguyễn'
   proc.wait(timeout=15);assert proc.returncode==0,(b/'log').read_text()
   print(json.dumps({'background_release_and_resume':'passed','notifications_received_while_hidden':'passed','native_NX_OSD_JSON_and_RGBA_banner':'passed','same_screen_restored':'passed','host_RSS_before_KiB':before,'host_RSS_hidden_KiB':hidden,'host_idle_cpu_percent':round(cpu,2),'physical_Brick_temperature_test':False},indent=2))
  finally:
   if proc.poll() is None:proc.terminate();proc.wait(timeout=5)
