#!/usr/bin/env python3
"""Configurable tab hiding includes music, wakes safely, excludes sheets and persists."""
import json,os,subprocess,tempfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[2]
OUT=Path(os.environ.get('DESK_TEST_OUT',tempfile.mkdtemp())).resolve();OUT.mkdir(exist_ok=True,parents=True)
for delay in [0,5,10,15,30,60]:
 with tempfile.TemporaryDirectory() as tmp:
  d=Path(tmp);(d/'data').mkdir();(d/'run').mkdir();(d/'data/settings.json').write_text(json.dumps({'desk_idle':delay,'loc_v':2}))
  jump=max(delay,5)*1000+1000
  script=f'J:1500 D:demo M:1 V:3,2 K:y J:{jump} R:900 E:{d}/idle.json S:{OUT}/music-idle-{delay}.png K:a R:400 E:{d}/awake.json S:{OUT}/music-awake-{delay}.png K:b K:x J:70000 R:100 E:{d}/sheet.json Q'
  env=dict(os.environ,NXT_DESK_RES=str(ROOT/'brick/res'),NXT_DESK_DATA=str(d/'data'),NXT_DESK_RUN=str(d/'run'),NXT_DESK_OFFLINE='1',NXT_SCRIPT=script)
  p=subprocess.run([str(ROOT/'brick/build/host/nxt-retro-desk')],env=env,capture_output=True,text=True,timeout=30)
  assert p.returncode==0,p.stderr
  idle=json.loads((d/'idle.json').read_text());awake=json.loads((d/'awake.json').read_text());sheet=json.loads((d/'sheet.json').read_text())
  assert idle['ambient']==bool(delay),(delay,idle)
  assert idle['gpu_viz'] and idle['tab']==2,(delay,idle)
  assert not awake['ambient'] and awake['tab']==2,(delay,awake)
  assert sheet['sheet']==2 and not sheet['ambient'],(delay,sheet)
  assert json.loads((d/'data/settings.json').read_text())['desk_idle']==delay
  print(delay,'seconds passed',flush=True)
with tempfile.TemporaryDirectory() as tmp:
 d=Path(tmp);(d/'data').mkdir();(d/'run').mkdir()
 script='J:1500 V:0,0 K:x '+ ' '.join(['K:down']*17)+f' K:right E:{d}/changed.json Q'
 env=dict(os.environ,NXT_DESK_RES=str(ROOT/'brick/res'),NXT_DESK_DATA=str(d/'data'),NXT_DESK_RUN=str(d/'run'),NXT_DESK_OFFLINE='1',NXT_SCRIPT=script)
 p=subprocess.run([str(ROOT/'brick/build/host/nxt-retro-desk')],env=env,capture_output=True,text=True,timeout=20);assert p.returncode==0,p.stderr
 assert json.loads((d/'changed.json').read_text())['desk_idle']==15
 assert json.loads((d/'data/settings.json').read_text())['desk_idle']==15
print('All idle settings, music visualizer retention, wake, sheet exclusion and saved settings passed.')
