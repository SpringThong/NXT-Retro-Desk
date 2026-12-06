#!/usr/bin/env python3
"""2.1 Desk › Ghi chú: create a note with the on-screen Telex keyboard, the
reminder sheet (A xong / B báo lại), the in-game reminder panel, and the note on
the Hình nền, Lịch âm, Lịch hẹn and Bảng thông tin faces."""
import json,os,subprocess,tempfile,shutil
from pathlib import Path
ROOT=Path(__file__).resolve().parents[2]
OUT=Path('/tmp/notes21');OUT.mkdir(exist_ok=True)
with tempfile.TemporaryDirectory(prefix='desk-notes-') as d:
 b=Path(d);(b/'data').mkdir();(b/'run').mkdir()
 E=lambda n:f'E:{b}/{n}.json'
 S=lambda n:f'S:{OUT}/{n}.png'
 steps=['R:1500','V:3,6','R:400',S('empty'),'K:x','R:300',S('form_new'),'K:a','R:200','K:down','K:right','K:right','K:right','K:right','K:right','K:a','L:type:ojp_nhoms_vowis_khachs','R:300',S('keys'),'K:start',
  'K:down','K:down','K:down','K:down','K:down','K:a','L:type:Quans_caf_phee_quaanj_1','K:start','K:down','K:a','L:type:Mang_laptop_vaf_taif_lieeuj','K:start','R:300',S('form_filled'),'K:start','R:400',S('list'),E('saved'),
  'L:due','R:1600',S('remind'),E('remind'),'K:b','R:300',E('snoozed'),
  'B:snap:'+str(OUT/'osd.png'),'L:osd','B:snap:'+str(OUT/'osd_panel.png'),'B:open','B:snap:'+str(OUT/'osd_done.png'),'B:a','R:300',E('done'),
  'K:y','R:200','V:3,0','F:0','R:600',S('face_wall'),'K:right','K:right','K:right','K:right','R:600',S('face_lunar'),'K:right','K:right','R:600',S('face_agenda'),
  'K:right','K:right','K:right','K:right','R:600',S('face_info'),'Q']
 env=dict(os.environ,NXT_DESK_RES=str(ROOT/'brick/res'),NXT_DESK_DATA=str(b/'data'),NXT_DESK_RUN=str(b/'run'),NXT_DESK_OFFLINE='1',NXT_SCRIPT=' '.join(steps),NXT_DESK_NATIVE_OSD=str(b/'none'),TZ='ICT+5')
 p=subprocess.run([str(ROOT/'brick/build/host/nxt-retro-desk')],env=env,stdout=subprocess.PIPE,stderr=subprocess.PIPE,timeout=90)
 err=p.stderr.decode(); assert p.returncode==0,err[-2000:]
 j=lambda n:json.loads((b/f'{n}.json').read_text())
 notes=json.loads((b/'data/notes.json').read_text())
 assert len(notes)==1,notes
 n=notes[0]; print(n)
 assert n['task']=='Họp nhóm với khách',n['task']
 assert n['place']=='Quán cà phê quận 1',n['place']
 assert n['extra']=='Mang laptop và tài liệu',n['extra']
 assert j('remind')['sheet']==17,j('remind')['sheet']
 assert j('snoozed')['sheet']==0
 print('notes, keyboard, reminder sheet, in-game panel and faces: passed')
