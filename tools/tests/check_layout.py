#!/usr/bin/env python3
"""Actual navigation, wallpaper/gallery isolation and photo-only rendering."""
import json,os,subprocess,tempfile
from pathlib import Path
from PIL import Image
import numpy as np
ROOT=Path(__file__).resolve().parents[2]
OUT=Path(os.environ.get('DESK_TEST_OUT',tempfile.mkdtemp(prefix='desk-layout-result-'))).resolve();OUT.mkdir(parents=True,exist_ok=True)
with tempfile.TemporaryDirectory(prefix='desk-layout-') as d:
 b=Path(d);(b/'data').mkdir();(b/'run').mkdir()
 script=f'J:1500 D:demo V:0,0 K:x K:down K:a W:200 R:120 S:{OUT}/wallpaper.png E:{b}/wall.json P:8 K:b K:b V:3,0 '
 for i in range(7):script+=f'E:{b}/nav{i}.json K:r1 '
 script+=f'V:3,5 K:x K:down K:a E:{b}/topic.json K:up K:a Z:{OUT}/photo-source.png S:{OUT}/photo-fullscreen.png E:{b}/show.json K:b E:{b}/back.json V:0,0 K:x P:12 Q'
 env=dict(os.environ,NXT_DESK_RES=str(ROOT/'brick/res'),NXT_DESK_DATA=str(b/'data'),NXT_DESK_RUN=str(b/'run'),NXT_DESK_OFFLINE='1',NXT_SCRIPT=script)
 p=subprocess.run([str(ROOT/'brick/build/host/nxt-retro-desk')],env=env,capture_output=True,text=True,timeout=60)
 (OUT/'layout.log').write_text(p.stderr);assert p.returncode==0,p.stderr
 read=lambda n:json.loads((b/n).read_text())
 assert read('wall.json')['sheet']==10,read('wall.json')
 assert [read(f'nav{i}.json')['tab'] for i in range(7)]==[0,1,2,4,6,5,0]
 topic=read('topic.json');assert topic['gallery_topic']==8 and topic['wall_topic']==3,topic
 show=read('show.json');assert show['show'] and show['gallery_interval']==4,show
 assert not read('back.json')['show'] and read('back.json')['tab']==5
 # Match the actual bilinear compositor sampling. No caption, chrome, tint or shade may remain.
 src=np.asarray(Image.open(OUT/'photo-source.png').convert('RGB')).astype(float)
 actual=np.asarray(Image.open(OUT/'photo-fullscreen.png').convert('RGB')).astype(float)
 h,w=actual.shape[:2];sh,sw=src.shape[:2]
 x=(np.arange(w)+.5)*sw/w-.5;y=(np.arange(h)+.5)*sh/h-.5
 ix=np.floor(x).astype(int);iy=np.floor(y).astype(int);fx=x-ix;fy=y-iy
 expected=np.zeros_like(actual)
 for j in range(2):
  for k in range(2):expected+=src[np.clip(iy+j,0,sh-1)[:,None],np.clip(ix+k,0,sw-1)[None,:]]*((fy if j else 1-fy)[:,None]*(fx if k else 1-fx)[None,:])[:,:,None]
 error=np.abs(expected-actual);assert error.max()<1.01,(error.max(),error.mean())
 print(json.dumps({'wallpaper_in_settings':'passed','desk_tab_ring_without_wallpaper':'passed','gallery_topic_separate_from_wallpaper':'passed','gallery_interval':'passed','fullscreen_pixel_comparison_max_error':round(float(error.max()),4),'fullscreen_exit':'passed'},indent=2))
