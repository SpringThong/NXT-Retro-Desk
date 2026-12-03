#!/usr/bin/env python3
"""Force the UI worker's incomplete staging phase while the committed spectrum is visible."""
import json,os,socket,subprocess,tempfile,time
from pathlib import Path
import numpy as np
from PIL import Image
ROOT=Path(__file__).resolve().parents[2]
OUT=Path(os.environ.get('DESK_TEST_OUT',tempfile.mkdtemp(prefix='desk-spectrum-commit-'))).resolve();OUT.mkdir(parents=True,exist_ok=True)
def wait(path):
 for _ in range(500):
  try:return json.loads(path.read_text())
  except(FileNotFoundError,json.JSONDecodeError):time.sleep(.02)
 raise AssertionError(str(path))
with tempfile.TemporaryDirectory(prefix='desk-spectrum-')as tmp:
 b=Path(tmp);(b/'data').mkdir();(b/'run').mkdir()
 script=f'J:1500 M:2 V:3,2 E:{b}/boot.json W:1400 J:4500 '
 for i in range(8):script+=f'K:{"up"if i%2==0 else"down"} I:{OUT}/gap{i}.png '
 script+='Q'
 env=dict(os.environ,NXT_DESK_RES=str(ROOT/'brick/res'),NXT_DESK_DATA=str(b/'data'),NXT_DESK_RUN=str(b/'run'),NXT_DESK_OFFLINE='1',NXT_SCRIPT=script)
 with (OUT/'log.txt').open('w')as log:
  p=subprocess.Popen([os.environ.get('DESK_TEST_BINARY',str(ROOT/'brick/build/host/nxt-retro-desk'))],env=env,stdout=log,stderr=log)
  try:
   boot=wait(b/'boot.json');s=socket.create_connection(('127.0.0.1',47800));s.settimeout(10);f=s.makefile('rb')
   def send(j):s.sendall((json.dumps(j)+'\n').encode())
   send({'t':'hello','role':'android','name':'Spectrum Android','code':boot['pair_code']});assert json.loads(f.readline())['t']=='welcome'
   send({'t':'media','title':'Real Android audio','artist':'Spotify','state':1,'vol':40,'dur':300000})
   send({'t':'spectrum','seq':1,'bands':[.7]*28})
   for i in range(8):
    while True:
     j=json.loads(f.readline())
     if j.get('t')=='media':break
    send({'t':'media_ack','id':j['id'],'ok':True});send({'t':'spectrum','seq':i+2,'bands':[.7]*28})
   p.wait(timeout=20);assert p.returncode==0,(OUT/'log.txt').read_text()
   assert (OUT/'log.txt').read_text().count('GPU_STAGE_GAP active=1')==8
   for i in range(8):
    a=np.array(Image.open(OUT/f'gap{i}.png').convert('RGB'));roi=a[540:640,450:980];red=(roi[:,:,0]>210)&(roi[:,:,1]<145)&(roi[:,:,2]<145);assert np.count_nonzero(red)>100,(i,np.count_nonzero(red))
   print('Eight incomplete UI passes leave the committed Android spectrum visible: passed')
  finally:
   if p.poll()is None:p.terminate();p.wait(timeout=5)
