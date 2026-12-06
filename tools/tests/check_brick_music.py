#!/usr/bin/env python3
"""2.0 Brick music source through the real host UI.
A: NX music service (NX Redux, or NXT Retro Music with its control socket): play/pause,
   next/previous, volume in the ROM's 0..20 steps and hold-to-seek reach the player.
B: NXT Retro Music without the control socket (Music 2.5 on Stock / NextUI): Desk reads
   its session STATUS and shows title/artist/cover/length from the file, sends no command."""
import json,os,socket,struct,subprocess,tempfile,threading,time,zlib
from pathlib import Path
ROOT=Path(__file__).resolve().parents[2]
OUT=Path(os.environ.get('DESK_TEST_OUT',tempfile.mkdtemp(prefix='desk-brick-music-shots-'))).resolve();OUT.mkdir(parents=True,exist_ok=True)
MAGIC=0x4e584d50
SNAP='<4if2if13iI1024h512s512s512s256s256s256s512s128s'
HDR='<IHHII'
def wait(p):
 for _ in range(500):
  try:return json.loads(p.read_text())
  except (FileNotFoundError,json.JSONDecodeError):time.sleep(.02)
 raise AssertionError(str(p))
def run(script,env_extra,log):
 env=dict(os.environ,NXT_DESK_OFFLINE='1',NXT_DESK_RES=str(ROOT/'brick/res'),NXT_SCRIPT=script,**env_extra)
 return subprocess.Popen([str(ROOT/'brick/build/host/nxt-retro-desk')],env=env,stdout=log,stderr=log)

def nx_server(path,commands,stop):
 state={'state':1,'pos':60000,'vol':10}
 srv=socket.socket(socket.AF_UNIX,socket.SOCK_STREAM);srv.bind(path);srv.listen(8);srv.settimeout(.2)
 while not stop.is_set():
  try:c,_=srv.accept()
  except socket.timeout:continue
  with c:
   c.settimeout(2);h=b''
   while len(h)<16:h+=c.recv(16-len(h))
   magic,ver,cmd,rid,plen=struct.unpack(HDR,h);payload=b''
   while len(payload)<plen:payload+=c.recv(plen-len(payload))
   value=struct.unpack('<i',payload)[0] if plen==4 else None
   if cmd!=1:commands.append((cmd,value))
   if cmd==7:state['state']=2 if state['state']==1 else 1
   if cmd==24:state['vol']=value
   if cmd==10:state['pos']=value
   snap=struct.pack(SNAP,state['state'],2,state['pos'],300000,state['vol']/20,0,0,1.0,44100,48000,1,0,1,1,state['state'],0,0,0,5,1,1,0x1f,*([0]*1024),b'',b'/mnt/SDCARD/Music/a.mp3',b'',b'Brick song',b'Brick artist',b'Brick album',b'',b'')
   body=struct.pack('<i128s',0,b'')+snap
   c.sendall(struct.pack(HDR,MAGIC,10,cmd,rid,len(body))+body)
 srv.close()

def png(w=8,h=8):
 raw=b''.join(b'\0'+bytes([200,60,40])*w for _ in range(h))
 chunk=lambda t,d:struct.pack('>I',len(d))+t+d+struct.pack('>I',zlib.crc32(t+d))
 return b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>IIBBBBB',w,h,8,2,0,0,0))+chunk(b'IDAT',zlib.compress(raw))+chunk(b'IEND',b'')
def id3_frame(fid,data):return fid.encode()+struct.pack('>I',len(data))+b'\0\0'+data
def mp3_file(path):
 frames=id3_frame('TIT2',b'\x03'+'Lạc Trôi'.encode())+id3_frame('TPE1',b'\x01\xff\xfe'+'Sơn Tùng M-TP'.encode('utf-16-le'))+id3_frame('TALB',b'\x00Album test')
 frames+=id3_frame('APIC',b'\x00image/png\x00\x03\x00'+png())
 size=len(frames);ss=bytes([(size>>21)&127,(size>>14)&127,(size>>7)&127,size&127])
 head=b'ID3\x03\x00\x00'+ss+frames
 # MPEG-1 Layer III 128 kbps 44.1 kHz stereo; Xing tag after 32 bytes of side info.
 frame=bytearray(b'\xff\xfb\x90\x00'+b'\0'*32+b'Xing'+struct.pack('>II',1,9188))
 frame+=b'\0'*(417-len(frame))
 path.write_bytes(head+bytes(frame)*4)

def session_server(path,track,stop):
 srv=socket.socket(socket.AF_UNIX,socket.SOCK_STREAM);srv.bind(path);srv.listen(4);srv.settimeout(.2)
 while not stop.is_set():
  try:c,_=srv.accept()
  except socket.timeout:continue
  with c:
   c.settimeout(1)
   try:req=c.recv(128)
   except socket.timeout:continue
   if req.startswith(b'STATUS'):c.sendall(f'HIDDEN pid=4242 playback=1 position_ms=42000 codec=MP3 track={track}\n'.encode())
   else:c.sendall(b'HIDDEN\n')
 srv.close()

with tempfile.TemporaryDirectory(prefix='desk-brick-music-') as d:
 b=Path(d);(b/'data').mkdir();(b/'run').mkdir();sock=str(b/'control.sock')
 commands=[];stop=threading.Event();th=threading.Thread(target=nx_server,args=(sock,commands,stop),daemon=True);th.start()
 shown,after=b/'shown.json',b/'after.json'
 script=f'R:1450 M:0 W:1500 K:r1 K:r1 R:1200 E:{shown} S:{OUT}/brick-music-service.png K:a R:700 K:up R:400 K:down R:400 K:right R:700 K:left R:700 K:right K:right K:right R:900 E:{after} Q'
 with (b/'log').open('w') as log:
  p=run(script,{'NXT_DESK_DATA':str(b/'data'),'NXT_DESK_RUN':str(b/'run'),'NX_MUSIC_SOCKET':sock,'NXT_MUSIC_SESSION_SOCKET':str(b/'none.sock')},log)
  try:
   first=wait(shown);assert first['title']=='Brick song' and first['media_state']==1 and first['volume']==50,first
   p.wait(timeout=30);assert p.returncode==0,(b/'log').read_text()[-2000:]
  finally:
   if p.poll() is None:p.terminate();p.wait(timeout=5)
   stop.set();th.join(2)
 ops=[c for c,_ in commands]
 assert ops[:5]==[7,24,24,8,9],commands
 assert commands[1]==(24,11) and commands[2]==(24,10),commands
 seeks=[v for c,v in commands if c==10];assert seeks and 60000<seeks[0]<=75000,commands
 print('A: NX music service — play/pause, volume 11/10 of 20, next, previous and seek',seeks[0],'ms passed')

with tempfile.TemporaryDirectory(prefix='desk-music-session-') as d:
 b=Path(d);(b/'data').mkdir();(b/'run').mkdir();track=b/'Music'/'song.mp3';track.parent.mkdir();mp3_file(track)
 sess=str(b/'session.sock');stop=threading.Event();th=threading.Thread(target=session_server,args=(sess,track,stop),daemon=True);th.start()
 shown,after=b/'shown.json',b/'after.json'
 script=f'R:1450 M:0 W:1500 K:r1 K:r1 R:1400 E:{shown} S:{OUT}/brick-music-session.png K:a R:500 K:up R:500 E:{after} Q'
 with (b/'log').open('w') as log:
  p=run(script,{'NXT_DESK_DATA':str(b/'data'),'NXT_DESK_RUN':str(b/'run'),'NX_MUSIC_SOCKET':str(b/'missing.sock'),'NXT_MUSIC_SESSION_SOCKET':sess},log)
  try:
   first=wait(shown)
   assert first['title']=='Lạc Trôi' and first['media_state']==1 and first['cover'],first
   p.wait(timeout=30);assert p.returncode==0,(b/'log').read_text()[-2000:]
   last=wait(after);assert last['volume']==55 and last['media_state']==1,last
  finally:
   if p.poll() is None:p.terminate();p.wait(timeout=5)
   stop.set();th.join(2)
 print('B: NXT Retro Music status only — title/artist/cover from ID3, system volume step, no crash on A passed')
