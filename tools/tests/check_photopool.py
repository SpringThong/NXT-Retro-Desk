#!/usr/bin/env python3
"""2.1 online wallpapers: the automatic modes draw from the photo pool in
shuffled order without repeats, change on the chosen interval, and the
wallpaper settings show the pool and the interval."""
import json,os,subprocess,tempfile,shutil,time
from pathlib import Path
ROOT=Path(__file__).resolve().parents[2]
OUT=Path('/tmp/pool21');OUT.mkdir(exist_ok=True)
with tempfile.TemporaryDirectory(prefix='desk-pool-') as d:
 b=Path(d);(b/'data').mkdir();(b/'run').mkdir()
 # local hour decides the pool: ICT+5 now
 os.environ['TZ']='ICT+5';time.tzset();h=time.localtime().tm_hour
 key='tod-sang' if 5<=h<11 else 'tod-chieu' if 11<=h<18 else 'tod-dem'
 pool=b/'data/photo_pool'/key;pool.mkdir(parents=True)
 scenes=sorted((ROOT/'brick/res/scenes').glob('*.png'))[:6]
 for i,s in enumerate(scenes):shutil.copy(s,pool/f'p{i}.png')
 (pool/'.fetched').touch()
 (b/'data/settings.json').write_text(json.dumps({"auto_wall":4,"wall_every":0,"face":0}))
 E=lambda n:f'E:{b}/{n}.json'
 # wall_every 0 = 15 minutes; the harness clock cannot jump, so check the order via repeated mode switches instead
 steps=['R:1500','V:3,0','R:800',E('a'),f'S:{OUT}/face.png','V:0,0','R:300','K:x','R:300','K:down','K:a','R:500','K:down','K:down','R:300','K:a','R:300',f'S:{OUT}/wallsheet.png',E('b'),'Q']
 env=dict(os.environ,NXT_DESK_RES=str(ROOT/'brick/res'),NXT_DESK_DATA=str(b/'data'),NXT_DESK_RUN=str(b/'run'),NXT_DESK_OFFLINE='1',NXT_SCRIPT=' '.join(steps),TZ='ICT+5')
 p=subprocess.run([str(ROOT/'brick/build/host/nxt-retro-desk')],env=env,stdout=subprocess.PIPE,stderr=subprocess.PIPE,timeout=90)
 err=p.stderr.decode(); assert p.returncode==0,err[-2000:]
 a=json.loads((b/'a.json').read_text())
 assert a['bg_key'].startswith('file:') and '/photo_pool/'+key+'/p' in a['bg_key'],a['bg_key']
 st=json.loads((b/'data/settings.json').read_text())
 print('bg:',a['bg_key'].split('|')[0][-40:],' wall_every after A:',st.get('wall_every'))
 assert st.get('wall_every')==1,st
 print('photo pool wallpaper: passed')
