#!/usr/bin/env python3
"""2.1 notifications in other scripts: Thai, Korean, Chinese, Japanese and
emoji render with real glyphs (no boxes) in the list, the banner and the
in-game banner. Screenshots go to /tmp/intl21 for a visual check."""
import os,subprocess,tempfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[2]
OUT=Path('/tmp/intl21');OUT.mkdir(exist_ok=True)
MSGS=[('LINE','สมชาย','สวัสดีครับ คืนนี้ไปกินข้าวกันไหม 🍜 ที่ร้านเดิมนะ'),
      ('KakaoTalk','김민지','오늘 저녁에 같이 게임할래? 😆 8시에 접속할게'),
      ('WeChat','王小明','我们明天下午三点在咖啡店见面吧，别忘了带游戏机！👍'),
      ('LINE','田中さん','明日の会議は10時からです。資料の準備をお願いします🙏'),
      ('Messenger','Thu Hà','Tối nay đi ăn lẩu không? 🍲❤️👍🏻 👨‍👩‍👧'),
      ('WeChat','李华','今天下午我们一起去图书馆复习吧，考试快到了，我还有很多题目没有做完，你可以帮我看看数学作业吗？晚上请你吃火锅！'),
      ('LINE','佐藤','明日の朝は雨が降るみたいなので、傘を忘れずに持ってきてくださいね。駅の改札で九時に待ち合わせしましょう。')]
with tempfile.TemporaryDirectory(prefix='desk-intl-') as d:
 b=Path(d);(b/'data').mkdir();(b/'run').mkdir()
 steps=['R:1500']
 for app,who,text in MSGS:
  steps.append('U:'+'|'.join(s.replace(' ','_') for s in (app,who,text)))
 steps+=['R:400',f'S:{OUT}/banner.png',f'B:snap:{OUT}/ingame.png','B:msg','R:300','V:2,0','R:1200',f'S:{OUT}/list.png','K:a','R:600',f'S:{OUT}/detail.png','Q']
 env=dict(os.environ,NXT_DESK_RES=str(ROOT/'brick/res'),NXT_DESK_DATA=str(b/'data'),NXT_DESK_RUN=str(b/'run'),NXT_DESK_OFFLINE='1',NXT_SCRIPT=' '.join(steps),NXT_DESK_NATIVE_OSD=str(b/'none'),TZ='ICT-9')
 p=subprocess.run([str(ROOT/'brick/build/host/nxt-retro-desk')],env=env,stdout=subprocess.PIPE,stderr=subprocess.PIPE,timeout=90)
 err=p.stderr.decode(); assert p.returncode==0,err[-2000:]
 assert 'cannot open' not in err,err
 for n in ('banner','ingame','list','detail'): assert (OUT/f'{n}.png').stat().st_size>1000,n
 print('Thai, Korean, Chinese, Japanese and emoji notifications rendered: see',OUT)
