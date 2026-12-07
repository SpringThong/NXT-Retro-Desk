#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Write ota/manifest.json for the Brick OTA from the exact ZIPs uploaded to the release.
Run after the release assets are final:  python3 tools/make-manifest.py dist
Upload the ZIPs first, then commit ota/manifest.json to main (Brick 1.6+ reads it from there)."""
import hashlib, json, sys
from pathlib import Path
ROOT = Path(__file__).resolve().parents[1]
VERSION, BUILD = '2.1', 21000
REPO = 'SpringThong/NXT-Retro-Desk'
dist = Path(sys.argv[1] if len(sys.argv) > 1 else ROOT / 'dist')
packages = {}
for rom, suffix in [('nxredux', 'NXRedux'), ('nextui', 'NextUI'), ('stock', 'Stock')]:
    name = f'NXT_Retro_Desk_v{VERSION}_{suffix}.zip'
    data = (dist / name).read_bytes()
    if len(data) > 64 << 20:
        raise SystemExit(f'{name} is larger than the 64 MiB OTA limit')
    packages[rom] = {'url': f'https://github.com/{REPO}/releases/download/v{VERSION}/{name}',
                     'sha256': hashlib.sha256(data).hexdigest(), 'size': len(data)}
manifest = {'schema': 1, 'version': VERSION, 'build': BUILD, 'packages': packages}
out = ROOT / 'ota' / 'manifest.json'
out.parent.mkdir(exist_ok=True)
out.write_text(json.dumps(manifest, indent=2) + '\n')
print(out.read_text())
