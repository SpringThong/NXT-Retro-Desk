#!/usr/bin/env python3
"""Open the actual pairing sheet via both routes, disconnected and connected."""
from pathlib import Path
import subprocess,os,tempfile,json
ROOT=Path(__file__).resolve().parents[2]
for connected in [False,True]:
 with tempfile.TemporaryDirectory(prefix='desk-pairing-menu-') as d:
  b=Path(d);(b/'data').mkdir();(b/'run').mkdir()
  script=f'J:1500 V:0,0 '+('D:demo ' if connected else '')+f'K:menu K:a E:{b}/quick.json K:b K:x K:a E:{b}/settings.json Q'
  env=dict(os.environ,NXT_DESK_RES=str(ROOT/'brick/res'),NXT_DESK_DATA=str(b/'data'),NXT_DESK_RUN=str(b/'run'),NXT_DESK_OFFLINE='1',NXT_SCRIPT=script)
  p=subprocess.run([str(ROOT/'brick/build/host/nxt-retro-desk')],env=env,stdout=subprocess.PIPE,stderr=subprocess.PIPE,timeout=20)
  assert p.returncode==0,p.stderr.decode()
  quick=json.loads((b/'quick.json').read_text());settings=json.loads((b/'settings.json').read_text())
  assert quick['sheet']==settings['sheet']==7,(quick['sheet'],settings['sheet'])
  assert len(quick['pair_code'])==6
  print(('PC/Android connected' if connected else 'Disconnected')+': MENU -> pairing and Settings -> pairing passed')
