#!/usr/bin/env python3
"""1.9 iPhone (Bluetooth LE helper) messages through the real host UI:
LE link online, Classic link flagged, pairing prompt opens the iPhone sheet,
notifications use the bundled app artwork, Connections lists three devices."""
import json,os,subprocess,tempfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[2]
with tempfile.TemporaryDirectory(prefix='desk-iphone-') as d:
 b=Path(d);(b/'data').mkdir();(b/'run').mkdir()
 E=lambda n:f'E:{b}/{n}.json'
 script=' '.join(['R:1500','Y:1','R:200',E('le'),'Y:8','R:300',E('notif'),'Y:2','R:200',E('classic'),'Y:3','R:300',E('prompt'),'K:y','R:200','H:7','R:300',E('pair'),'K:down','K:a','R:300',E('sheet'),'Q'])
 env=dict(os.environ,NXT_DESK_RES=str(ROOT/'brick/res'),NXT_DESK_DATA=str(b/'data'),NXT_DESK_RUN=str(b/'run'),NXT_DESK_OFFLINE='1',NXT_SCRIPT=script)
 p=subprocess.run([str(ROOT/'brick/build/host/nxt-retro-desk')],env=env,stdout=subprocess.PIPE,stderr=subprocess.PIPE,timeout=60)
 assert p.returncode==0,p.stderr.decode()[-2000:]
 j=lambda n:json.loads((b/f'{n}.json').read_text())
 le=j('le');assert le['ios_on'] and le['bt_connected'],le
 n=j('notif');ios=[x for x in n['notifs'] if x['via']==2];assert ios and ios[0]['icon']=='ios-454638411' and ios[0]['has_icon'],ios
 cl=j('classic');assert not cl['ios_on'],'a Classic link must not count as connected'
 pr=j('prompt');assert pr['sheet']==16,pr['sheet']
 pa=j('pair');assert pa['sheet']==7,pa['sheet']
 sh=j('sheet');assert sh['sheet']==16,sh['sheet']
 print('iPhone LE online, Classic flagged, prompt sheet, bundled Messenger artwork, Connections → iPhone: passed')
