# NXT Desk protocol (2.0)

JSON objects delimited by newline over TCP 47800. Maximum line buffer 256 KiB.
UDP 47801 announces discovery. Pair with the current six-digit code, store the returned token, then reconnect using that token.

Client hello has `t:hello`, role `pc` or `android`, `name`, `ver` and either `code` or `token`.
Brick returns `t:welcome`, `token`, `name`, `ver`.
The iOS source number is used by the Bluetooth LE iPhone helper (`bin/tg5040/nxt-desk-ancs`, ANCS/AMS), not by TCP clients. Phone Link relaying stays inactive.

Media, notification, assets, commands and ping retain the previous PC/Android packet fields.
Asset IDs are SHA-256 digests. Media/spectrum commands use sequence numbers, acknowledgements and existing retry/deduplication handling.

## Calendar / Tasks snapshots

Only an authenticated Android client may send `t:cal`. Version 2:

```json
{"t":"cal","v":2,"events_at":1796290000,"events":[{"id":"event:instance","t":1796290000,"end":1796293600,"all_day":false,"n":"Meeting","w":"Room 2","cal":"Work","src":0}],"notes_at":1796290000,"notes":[{"id":"task","n":"Read manual","body":"Read chapter 2","due":"2026-12-04","app":"Personal","done":false,"src":0}],"calendar_status":"Loaded","tasks_status":"Loaded"}
```

Events and notes are independent complete snapshots. Omit an array on failed fetch to retain its previous data. An empty valid array clears that component. Component timestamps are successful source fetch times, not times of cache replay. `cached:true` may label a replay.
Limits: 64 events and 32 Tasks. Calendar events carry local display epoch seconds for all-day dates converted from Calendar Provider UTC dates. Task due values are date strings, not timestamps.

Brick sends `{"t":"cal_request"}` to Android when the user refreshes. The phone authorizes Google locally and sends data, never Google credentials/tokens. Refresh and display are read-only in this test build. No task update/delete command exists.

Snapshots persist as `agenda-v2.json` with atomic file replacement. Legacy agenda.bin is parsed with its old struct layout when no JSON cache exists.

## Media seek (1.9)

Clients that can seek add `"seek":true` to each `t:media` snapshot (Android: the player allows ACTION_SEEK_TO / fast-forward / rewind; Windows: GSMTC `IsPlaybackPositionEnabled`). Only then does the Brick send

```json
{"t":"media","op":"seek","v":95000,"step":10000,"id":1796290000000001}
```

`v` is the target position in milliseconds (the Brick's estimate from the last snapshot), `step` the signed delta in milliseconds for players that only fast-forward/rewind. The client replies with the usual `media_ack` and a fresh snapshot. Clients from 1.6 never report `seek`, so they never receive this op (1.6 would have treated an unknown op as pause/toggle).

## Nhạc trên Brick (2.0)

Nguồn **Brick** dùng giao thức dịch vụ nhạc NX Redux v2.1.2 (`brick/src/third_party/nx_music_protocol.h`) qua Unix socket `$NX_MUSIC_SOCKET`, mặc định `/tmp/trimui_music/control.sock`, trên cả ba ROM:

- `SNAPSHOT` mỗi 500 ms khi đang mở Nghe nhạc; `TOGGLE`, `NEXT`, `PREVIOUS`, `SEEK` (vị trí ms, chỉ khi `capabilities` có `MUSIC_CAP_SEEK`).
- `SET_VOLUME` nhận **0..20** (nấc âm lượng của ROM). `snapshot.volume` là 0..1.

Không có socket đó (NXT Retro Music 2.5 trên Stock/NextUI), Desk đọc socket phiên của Music, chỉ để hiển thị: gửi `STATUS\n`, nhận `VISIBLE|HIDDEN pid=… playback=0|1|2 position_ms=… codec=… track=<đường dẫn>`. Đường dẫn thử lần lượt: `$NXT_MUSIC_SESSION_SOCKET`, `/tmp/nxt-retro-music-stock-<uid>/session.sock`, `/tmp/nxt-retro-music-spotify-<uid>.sock`, `/tmp/nxt-retro-music-nxredux-<uid>.sock`, `/tmp/nxt-retro-music-<uid>.sock`. Tên bài, ca sĩ, album, bìa và độ dài đọc từ file (ID3v2, FLAC, WAV; MP3 Xing/VBRI) hoặc ảnh `cover/folder/front.jpg` cạnh bài. Âm lượng lúc này đổi âm lượng máy (libmsettings).

Muốn Desk điều khiển Music trên Stock/NextUI, Music chỉ cần mở cùng dịch vụ nhạc ở trên (xem `docs/NXT_RETRO_MUSIC_CONG_DIEU_KHIEN.md`).
