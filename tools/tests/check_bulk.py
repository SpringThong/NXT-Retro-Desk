#!/usr/bin/env python3
"""Bulk deletion pins selected records across insertion, filtered tabs and confirmation."""
from pathlib import Path
import json,os,subprocess,tempfile
ROOT=Path(__file__).resolve().parents[2]
OUT=Path(os.environ.get('DESK_TEST_OUT',tempfile.mkdtemp(prefix='desk-bulk-result-'))).resolve();OUT.mkdir(parents=True,exist_ok=True)
with tempfile.TemporaryDirectory(prefix='desk-bulk-') as tmp:
 b=Path(tmp);(b/'data').mkdir();(b/'run').mkdir()
 script=f'J:1500 D:demo V:2,0 K:x K:a K:down K:a S:{OUT}/bulk.png E:{b}/picked.json N:1 K:y N:1 K:a E:{b}/deleted.json V:2,1 K:x K:x E:{b}/all.json K:y N:1 K:a E:{b}/filtered.json K:x K:a K:b E:{b}/cancel.json Q'
 env=dict(os.environ,NXT_DESK_RES=str(ROOT/'brick/res'),NXT_DESK_DATA=str(b/'data'),NXT_DESK_RUN=str(b/'run'),NXT_DESK_OFFLINE='1',NXT_SCRIPT=script)
 p=subprocess.run([os.environ.get('DESK_TEST_BINARY',str(ROOT/'brick/build/host/nxt-retro-desk'))],env=env,capture_output=True,text=True,timeout=40);assert p.returncode==0,p.stderr
 (OUT/'bulk.log').write_text(p.stderr)
 read=lambda name:json.loads((b/name).read_text())
 picked=read('picked.json');assert picked['multi'] and sum(n['selected']for n in picked['notifs'])==2,picked
 removed=read('deleted.json');assert len(removed['notifs'])==5 and not removed['multi'],removed
 all=read('all.json');assert sum(n['selected']for n in all['notifs'])==4 and all['tab']==1,all
 rest=read('filtered.json');assert len(rest['notifs'])==2 and sorted(n['src']for n in rest['notifs'])==[0,2],rest
 canceled=read('cancel.json');assert not canceled['multi'] and canceled['sec']==2 and not any(n['selected']for n in canceled['notifs']),canceled
 print('Two selected records deleted; late arrivals preserved; select-all respects source filter; B cancels selection: passed')
