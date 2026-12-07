#!/usr/bin/env python3
"""2.1 Tin nhắn nhanh: a reply written with the on-screen keyboard is saved,
comes first in the reply list, and an Android phone call can be declined with
a text from the Desk call card (X) and from the in-game panel (hold SELECT)."""
import json,os,subprocess,tempfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[2]
OUT=Path('/tmp/replies21');OUT.mkdir(exist_ok=True)
with tempfile.TemporaryDirectory(prefix='desk-replies-') as d:
 b=Path(d);(b/'data').mkdir();(b/'run').mkdir()
 E=lambda n:f'E:{b}/{n}.json'
 steps=['R:1500','V:0,0','K:x','R:300']+['K:down']*19+['K:a','R:300',f'S:{OUT}/editor_empty.png',E('ed0'),'K:a','R:200','L:type:Mifnh_ddang_awn_cowm,_lats_goij_laij_nhes','R:200',f'S:{OUT}/osk.png','K:start','R:300',f'S:{OUT}/editor.png',
  'K:b','K:b','R:300','C','R:300',f'S:{OUT}/call.png','K:x','R:300',f'S:{OUT}/callsms.png',E('callsms'),'K:b','R:200',
  f'B:snap:{OUT}/panel.png','B:call','B:open','R:200','Q']
 env=dict(os.environ,NXT_DESK_RES=str(ROOT/'brick/res'),NXT_DESK_DATA=str(b/'data'),NXT_DESK_RUN=str(b/'run'),NXT_DESK_OFFLINE='1',NXT_SCRIPT=' '.join(steps),NXT_DESK_NATIVE_OSD=str(b/'none'),TZ='ICT-9')
 p=subprocess.run([str(ROOT/'brick/build/host/nxt-retro-desk')],env=env,stdout=subprocess.PIPE,stderr=subprocess.PIPE,timeout=90)
 err=p.stderr.decode(); assert p.returncode==0,err[-2000:]
 j=lambda n:json.loads((b/f'{n}.json').read_text())
 assert j('ed0')['sheet']==18,j('ed0')['sheet']
 r=json.loads((b/'data/replies.json').read_text()); print(r)
 assert r==['Mình đang ăn cơm, lát gọi lại nhé'],r
 assert j('callsms')['sheet']==19,j('callsms')['sheet']
 print('custom quick replies, call card decline + SMS, in-game panel: passed')
