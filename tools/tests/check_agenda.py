#!/usr/bin/env python3
"""Exercise authenticated Android snapshots, partial updates, offline reload, UI and no iOS transport."""
import os,json,socket,subprocess,tempfile,time
from pathlib import Path
ROOT=Path(__file__).resolve().parents[2]
OUT=Path(os.environ.get('DESK_TEST_OUT',tempfile.mkdtemp())).resolve();OUT.mkdir(exist_ok=True,parents=True)
def wait(path,check=lambda j:True):
 for _ in range(400):
  try:
   data=json.loads(path.read_text())
   if check(data):return data
  except(FileNotFoundError,json.JSONDecodeError):pass
  time.sleep(.02)
 raise AssertionError(str(path))
with tempfile.TemporaryDirectory(prefix='agenda-test-')as tmp:
 d=Path(tmp);(d/'data').mkdir();(d/'run').mkdir()
 # Old iOS-on preference must not launch its helper in this release.
 (d/'data/settings.json').write_text('{"bt_ancs":1}')
 script=f'J:1500 V:3,0 E:{d}/boot.json W:1400 K:x E:{d}/agenda.json S:{OUT}/agenda-calendar.png S:{OUT}/calendar-list.png K:a E:{d}/detail.json S:{OUT}/agenda-detail.png K:down K:b K:y W:500 K:b E:{d}/done.json Q'
 env=dict(os.environ,NXT_DESK_RES=str(ROOT/'brick/res'),NXT_DESK_DATA=str(d/'data'),NXT_DESK_RUN=str(d/'run'),NXT_DESK_OFFLINE='1',NXT_SCRIPT=script)
 log=(OUT/'agenda.log').open('w');p=subprocess.Popen([str(ROOT/'brick/build/host/nxt-retro-desk')],env=env,stdout=log,stderr=log)
 try:
  boot=wait(d/'boot.json');s=socket.create_connection(('127.0.0.1',47800));s.settimeout(8);f=s.makefile('rb')
  def send(j):s.sendall((json.dumps(j,ensure_ascii=False)+'\n').encode())
  send({'t':'hello','role':'android','name':'OnePlus 11','code':boot['pair_code']});assert json.loads(f.readline())['t']=='welcome'
  now=int(time.time());calendar={'t':'cal','v':2,'events_at':now,'events':[{'id':'event','t':now-7200,'end':now+7200,'all_day':True,'n':'Lịch cả ngày tiếng Việt','cal':'Google Calendar','w':'Thủ Đức'}]}
  send(calendar)
  snapshot=d/'data/agenda-v2.json';wait(snapshot,lambda j:len(j['events'])==1)
  send({'t':'cal','v':2,'notes_at':now,'notes':[{'id':'task','n':'Ôn PLC','body':'Ôn S7-1200\nĐọc sơ đồ điện và làm bài tập.\n'+'Nội dung dài để đọc nhiều trang. '*30,'app':'Việc cá nhân','due':'2026-12-04','done':False}]})
  state=wait(snapshot,lambda j:len(j['notes'])==1);assert state['events'][0]['n']==calendar['events'][0]['n']
  # A failed/partial calendar response cannot erase the Tasks snapshot.
  send({'t':'cal','v':2,'events':[{'t':-1}],'calendar_status':'Calendar chưa đọc được'})
  time.sleep(.1);state=json.loads(snapshot.read_text());assert len(state['events'])==len(state['notes'])==1
  send({'t':'ios','on':True,'name':'must stay disabled'});send({'t':'notif','src':'ios','id':'ios-old','text':'must not appear'})
  assert wait(d/'agenda.json')['sheet']==11
  assert wait(d/'detail.json')['sheet']==12
  # Manual refresh should use the authenticated Android link.
  seen=[]
  while True:
   row=json.loads(f.readline());seen.append(row)
   if row.get('t')=='cal_request':break
  send({'t':'notif','id':'android-note','app':'Zalo','from':'Bạn','text':'Tin Android bình thường'})
  p.wait(timeout=15);assert p.returncode==0
  done=wait(d/'done.json');assert not done['ios_on'] and not done['bt_connected'];assert {n['id']for n in done['notifs']}=={'android-note'}
  assert len(json.loads(snapshot.read_text())['notes'])==1
  s.close();f.close()
  env['NXT_SCRIPT']=f'J:1500 V:3,0 K:x S:{OUT}/agenda-offline.png E:{d}/offline.json Q'
  p=subprocess.Popen([str(ROOT/'brick/build/host/nxt-retro-desk')],env=env,stdout=log,stderr=log);p.wait(timeout=15);assert p.returncode==0
  assert wait(d/'offline.json')['sheet']==11
  assert len(json.loads(snapshot.read_text())['notes'])==1
  print('Calendar detail, all-day/ongoing retention, old cache compatibility, malformed snapshots preserved, refresh, offline reload and iOS suppressed: passed')
 finally:
  if p.poll()is None:p.terminate();p.wait(timeout=5)
  log.close()
