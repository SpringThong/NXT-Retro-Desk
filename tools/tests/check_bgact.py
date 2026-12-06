#!/usr/bin/env python3
"""2.1 in-game actions: the banner offers "hold SELECT", the panel lists the
quick replies / call actions, A sends, the iPhone decline goes to the helper as
an ANCS negative action, and the iPhone battery from the helper reaches Desk."""
import json,os,subprocess,tempfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[2]
with tempfile.TemporaryDirectory(prefix='desk-bgact-') as d:
 b=Path(d);(b/'data').mkdir();(b/'run').mkdir()
 E=lambda n:f'E:{b}/{n}.json'
 S=lambda n:f'B:snap:{b}/{n}.png'
 script=' '.join(['R:1500','N','R:200',S('msg'),'B:msg',S('panel'),'B:open','B:down',S('sent'),'B:a','R:200',E('reply'),
  'Y:1','R:200','Y:10','R:300',E('call'),S('call'),'B:call',S('callpanel'),'B:open',S('declined'),'B:a','R:300',E('after'),
  'Y:11','Y:12','R:300',E('bat'),'Q'])
 env=dict(os.environ,NXT_DESK_RES=str(ROOT/'brick/res'),NXT_DESK_DATA=str(b/'data'),NXT_DESK_RUN=str(b/'run'),NXT_DESK_OFFLINE='1',NXT_SCRIPT=script,NXT_DESK_NATIVE_OSD=str(b/'none'))
 p=subprocess.run([str(ROOT/'brick/build/host/nxt-retro-desk')],env=env,stdout=subprocess.PIPE,stderr=subprocess.PIPE,timeout=60)
 err=p.stderr.decode()
 assert p.returncode==0,err[-2000:]
 j=lambda n:json.loads((b/f'{n}.json').read_text())
 for n in ['msg','panel','sent','call','callpanel','declined']:assert (b/f'{n}.png').stat().st_size>2000,n
 r=j('reply');z=[x for x in r['notifs'] if x['id']=='n1'];assert z and z[0]['replied'],z
 c=j('call');assert c['call_active'] and c['call_flags']==24 and c['call_id']=='7-00000033',c
 assert 'host ANCS> {"t":"call","op":"reject","id":"7-00000033"}' in err,err[-1500:]
 a=j('after');assert not a['call_active'],a
 bt=j('bat');assert bt['ios_bat']==64,bt['ios_bat']
 assert any(x['kind']==2 for x in bt['notifs']),'missed call notif'
 print('banner hint, quick reply panel, iPhone decline via ANCS, iPhone battery: passed')
 import shutil;out=Path('/tmp/bgact');out.mkdir(exist_ok=True)
 for n in ['msg','panel','sent','call','callpanel','declined']:shutil.copy(b/f'{n}.png',out/f'{n}.png')
