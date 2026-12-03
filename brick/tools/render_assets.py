#!/usr/bin/env python3
"""Render the demo's painted scenes and line icons to PNG so the Brick app
shows exactly the same artwork as the HTML demo.

Usage: python3 render_assets.py <demo 1_base.js> <out res dir>
Needs Playwright + Chromium (development machine only)."""
import asyncio, json, sys, pathlib
from playwright.async_api import async_playwright

BASE_JS = pathlib.Path(sys.argv[1]).read_text()
OUT = pathlib.Path(sys.argv[2])
SCENES = ['dawn', 'day', 'hot', 'cloud', 'rain', 'storm', 'night', 'cold', 'pines', 'karst', 'terr', 'lant', 'sea']

PAGE = """<!doctype html><html><head><style>html,body{margin:0;background:transparent}
#sc{width:1024px;height:768px;background-size:cover;background-position:center}
.ic{width:96px;height:96px;display:block}</style></head><body><div id=sc></div><div id=icons></div>
<script>(()=>{%s
window.__scene=k=>{document.getElementById('sc').style.backgroundImage=sceneURL(k)};
window.__icons=()=>Object.keys(IP);
window.__icon=n=>{const f=FILLED[n];document.getElementById('icons').innerHTML=`<svg class="ic" viewBox="0 0 24 24" xmlns="http://www.w3.org/2000/svg" style="fill:${f?'#fff':'none'};stroke:${f?'none':'#fff'};stroke-width:1.8;stroke-linecap:round;stroke-linejoin:round">${IP[n]}</svg>`};
})()</script></body></html>"""


async def main():
    stub = "const $=(s,r=document)=>r.querySelector(s);"
    js = BASE_JS.replace("const $=(s,r=document)=>r.querySelector(s);", stub)
    async with async_playwright() as p:
        b = await p.chromium.launch(executable_path='/usr/bin/google-chrome', args=['--no-sandbox'])
        pg = await b.new_page(viewport={'width': 1024, 'height': 768}, device_scale_factor=1)
        await pg.set_content(PAGE % js)
        (OUT / 'scenes').mkdir(parents=True, exist_ok=True)
        for k in SCENES:
            await pg.evaluate(f"__scene({json.dumps(k)})")
            await pg.wait_for_timeout(250)
            await pg.locator('#sc').screenshot(path=str(OUT / 'scenes' / f'{k}.png'))
        (OUT / 'icons').mkdir(parents=True, exist_ok=True)
        names = await pg.evaluate("__icons()")
        for n in names:
            await pg.evaluate(f"__icon({json.dumps(n)})")
            await pg.locator('.ic').screenshot(path=str(OUT / 'icons' / f'{n}.png'), omit_background=True)
        print(len(SCENES), 'scenes,', len(names), 'icons')
        await b.close()

asyncio.run(main())
