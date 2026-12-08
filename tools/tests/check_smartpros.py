#!/usr/bin/env python3
"""2.1.1 Smart Pro S (tg5050, 1280x720): Desk lays out natively in 16:9 (layout unit
from the panel height, screens spread to the full width), in-game banners are centred
and capped, and Brick stays exactly 1024x768 with the old unit."""
import json, os, subprocess, tempfile
from pathlib import Path
from PIL import Image

ROOT = Path(__file__).resolve().parents[2]
OUT = Path('/tmp/smartpros21'); OUT.mkdir(exist_ok=True)

def run(size, platform, steps):
    with tempfile.TemporaryDirectory(prefix='desk-sps-') as d:
        b = Path(d)
        for n in ('data', 'run', 'osd'): (b / n).mkdir()
        (b / 'data/settings.json').write_text('{"dim":0,"desk_idle":0}')
        env = dict(os.environ, NXT_HOST_SCREEN=size, PLATFORM=platform, NXT_DESK_RES=str(ROOT / 'brick/res'),
                   NXT_DESK_DATA=str(b / 'data'), NXT_DESK_RUN=str(b / 'run'), NXT_DESK_OFFLINE='1',
                   NXT_DESK_NATIVE_OSD=str(b / 'osd'), NXT_SCRIPT=steps, TZ='ICT-7')
        p = subprocess.run([str(ROOT / 'brick/build/host/nxt-retro-desk')], env=env, stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=120)
        assert p.returncode == 0, p.stderr.decode()[-2000:]
        t = b / 'osd/osd_toast_msg'
        return json.loads(t.read_text()) if t.exists() else None

toast = run('1280x720', 'tg5050', f'R:1500 D R:500 S:{OUT}/home.png V:1,0 R:1200 S:{OUT}/pc.png V:3,0 F:1 R:1500 S:{OUT}/analog.png B:msg R:300 Q')
for n in ('home', 'pc', 'analog'):
    assert Image.open(OUT / f'{n}.png').size == (1280, 720), n
# 1.1 * 96 units of 9.6 px = 1056 px, centred on the 1280 px panel
assert toast and toast['w'] == 1056 and abs(toast['x'] + toast['w'] / 2 - 640) <= 1, toast

# analog face: the dial + date group is centred, so the dial's left edge moves well right of 4:3's
im = Image.open(OUT / 'analog.png').convert('L')
row = [im.getpixel((x, 360)) for x in range(1280)]
first_light = next(x for x in range(1280) if row[x] > 200)   # cream dial face
assert first_light > 140, ('dial still at the 4:3 position', first_light)

brick = run('1024x768', 'tg5040', f'R:1500 D R:500 S:{OUT}/brick_home.png B:msg R:300 Q')
assert Image.open(OUT / 'brick_home.png').size == (1024, 768)
assert brick and brick['w'] == 962 and brick['x'] == 31, brick   # Brick banner unchanged since 2.0
print('Smart Pro S: native 1280x720 layout, analog face centred, in-game banner centred; Brick unchanged')
