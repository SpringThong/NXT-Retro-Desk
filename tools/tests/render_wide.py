#!/usr/bin/env python3
"""Render every main screen at a given panel size into a folder, plus contact sheets.
Usage: render_wide.py OUTDIR [WxH]   (default 1280x720, the Smart Pro S panel)"""
import os, subprocess, sys, tempfile
from pathlib import Path
from PIL import Image

ROOT = Path(__file__).resolve().parents[2]
OUT = Path(sys.argv[1]); OUT.mkdir(parents=True, exist_ok=True)
SIZE = sys.argv[2] if len(sys.argv) > 2 else '1280x720'
W, H = map(int, SIZE.split('x'))
SHOTS = []
def shot(name, *steps):
    SHOTS.append((name, list(steps)))

shot('home', 'V:0,0', 'R:1200')
for f in range(12):
    shot(f'face{f:02d}', 'V:3,0', f'F:{f}', 'R:1500')
shot('weather', 'V:3,1', 'R:1500')
shot('music', 'V:3,2', 'R:1500')
shot('focus', 'V:3,4', 'R:1500')
shot('gallery', 'V:3,5', 'R:1500')
shot('notes', 'V:3,6', 'R:1500')
shot('notif', 'V:2,0', 'R:1200')
for t in range(3):
    shot(f'pc{t}', f'V:1,{t}', 'R:1500')
for name, sh in [('quick', 1), ('settings', 2), ('reply', 5), ('exit', 6), ('pair', 7), ('agenda', 11), ('about', 13), ('ota', 14), ('iphone', 16), ('remind', 17), ('replies', 18), ('callsms', 19), ('city', 20)]:
    shot(f'sheet_{name}', 'V:3,0', 'F:11', 'R:600', f'H:{sh}', 'R:900')
shot('call', 'V:0,0', 'R:600', 'C', 'R:1200')
shot('banner', 'V:3,0', 'F:2', 'R:600', 'N', 'R:700')
shot('osk', 'V:3,6', 'R:800', 'K:x', 'R:900')

with tempfile.TemporaryDirectory(prefix='desk-wide-') as d:
    b = Path(d)
    for n in ('data', 'run', 'osd'): (b / n).mkdir()
    (b / 'data/settings.json').write_text('{"dim":0,"desk_idle":0}')   # keep the screen awake, chrome visible
    steps = ['R:1500', 'D', 'R:500']
    for name, st in SHOTS:
        steps += ['H:0', 'K:b', 'R:200'] if name.startswith(('sheet', 'osk', 'call')) else []
        steps += st + [f'S:{OUT}/{name}.png']
        if name.startswith(('sheet', 'osk')): steps += ['K:menu', 'K:b', 'K:b', 'R:400']
        if name == 'call': steps += ['K:b', 'R:600']
    steps.append('Q')
    env = dict(os.environ, NXT_HOST_SCREEN=SIZE, PLATFORM='tg5050' if W * 3 > H * 4 else 'tg5040',
               NXT_DESK_RES=str(ROOT / 'brick/res'), NXT_DESK_DATA=str(b / 'data'), NXT_DESK_RUN=str(b / 'run'),
               NXT_DESK_OFFLINE='1', NXT_DESK_NATIVE_OSD=str(b / 'osd'), NXT_SCRIPT=' '.join(steps), TZ='ICT-7')
    p = subprocess.run([str(ROOT / 'brick/build/host/nxt-retro-desk')], env=env, stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=600)
    if p.returncode: print(p.stderr.decode()[-3000:]); sys.exit(1)

names = [n for n, _ in SHOTS]
for k in range(0, len(names), 6):
    grp = names[k:k + 6]; tw, th = W // 2, H // 2
    sheet = Image.new('RGB', (tw * 2, th * 3), (40, 40, 40))
    for i, n in enumerate(grp):
        sheet.paste(Image.open(OUT / f'{n}.png').convert('RGB').resize((tw, th)), ((i % 2) * tw, (i // 2) * th))
    sheet.save(OUT / f'_sheet{k // 6:02d}.png')
print(len(names), 'screens in', OUT)
