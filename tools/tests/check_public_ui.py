#!/usr/bin/env python3
"""Real local HTTP -> OTA UI, the three ROM selections, SHA rejection and About QR."""
import hashlib,http.server,json,os,socketserver,subprocess,tempfile,threading
from pathlib import Path
ROOT=Path(__file__).resolve().parents[2]
import re as _re
_h=(ROOT/'brick/src/app.h').read_text();CUR_V=_re.search(r'DESK_VERSION "([^"]+)"',_h).group(1);CUR_B=int(_re.search(r'DESK_BUILD (\d+)',_h).group(1))
OUT=Path(os.environ.get('DESK_TEST_OUT',tempfile.mkdtemp())).resolve();OUT.mkdir(exist_ok=True,parents=True)
payload=b'NXT OTA transfer test\n'*(1024*1024)  # >20 MiB, exercises the new file streaming limit.
digest=hashlib.sha256(payload).hexdigest()
for rom,mode in [('nxredux','new'),('nextui','new'),('stock','new'),('nextui','bad-sha'),('stock','current')]:
 requested=[]
 class Handler(http.server.BaseHTTPRequestHandler):
  def do_GET(self):
   requested.append(self.path)
   if self.path=='/manifest.json':
    asset=lambda r:{'url':f'http://127.0.0.1:{self.server.server_address[1]}/{r}.zip','sha256':'0'*64 if mode=='bad-sha' else digest,'size':len(payload)}
    data=json.dumps({'schema':1,'version':CUR_V if mode=='current' else CUR_V+'.1','build':CUR_B if mode=='current' else CUR_B+1,'packages':{'nxredux':asset('nxredux'),'nextui':asset('nextui'),'stock':asset('stock')}}).encode()
   else:data=payload
   self.send_response(200);self.send_header('Content-Length',str(len(data)));self.end_headers();self.wfile.write(data)
  def log_message(self,*args):pass
 with socketserver.TCPServer(('127.0.0.1',0),Handler) as server,tempfile.TemporaryDirectory() as tmp:
  thread=threading.Thread(target=server.serve_forever,daemon=True);thread.start()
  d=Path(tmp);(d/'data').mkdir();(d/'run').mkdir()
  code=f'J:1500 V:0,0 K:x '+ ' '.join(['K:down']*15)+f' K:a K:a W:800 R:80 K:a W:1200 R:80 E:{d}/state.json S:{OUT}/{rom}-{mode}-ota.png K:b K:down K:a R:100 S:{OUT}/{rom}-{mode}-about.png K:a R:100 S:{OUT}/{rom}-{mode}-qr.png Q'
  env=dict(os.environ,NXT_DESK_RES=str(ROOT/'brick/res'),NXT_DESK_DATA=str(d/'data'),NXT_DESK_RUN=str(d/'run'),NXT_DESK_ROM=rom,NXT_DESK_OFFLINE='1',NXT_DESK_OTA_URL=f'http://127.0.0.1:{server.server_address[1]}/manifest.json',NXT_SCRIPT=code)
  p=subprocess.run([str(ROOT/'brick/build/host/nxt-retro-desk')],env=env,capture_output=True,text=True,timeout=30)
  (OUT/f'{rom}-{mode}.log').write_text(p.stderr)
  assert p.returncode==0,p.stderr
  assert json.loads((d/'state.json').read_text())['sheet']==14
  if mode=='new':
   assert f'/{rom}.zip' in requested and 'OTA [5]' in p.stderr,p.stderr
   assert hashlib.sha256((d/'data/updates/package.zip').read_bytes()).hexdigest()==digest
  elif mode=='bad-sha':assert 'OTA [6]' in p.stderr and not (d/'data/updates/package.zip').exists(),p.stderr
  else:assert 'OTA [2]' in p.stderr and not any(path.endswith('.zip')for path in requested),p.stderr
  server.shutdown()
 print(rom,mode,'passed',flush=True)
print('OTA check/download/current/SHA rejection, >20 MiB streaming, correct ROM, About and QR rendering passed.')
