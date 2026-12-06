# Mở cổng điều khiển của NXT Retro Music trên Stock / NextUI

Ghi chú cho người build NXT Retro Music. Desk 2.0 đã điều khiển được Music trên mọi ROM; phần còn thiếu nằm ở Music.

## Hiện trạng (Music 2.5.3)

- Bản **NX Redux** của Music chạy máy chủ dịch vụ nhạc NX Redux tại `/tmp/trimui_music/control.sock` (`upstream/src/nxt_nxredux.c` + `nxt_nx_server.inc`). Desk, menu NX Redux… điều khiển qua đó: phát/dừng, bài trước/sau, tua, âm lượng, bìa, phổ.
- Bản **Stock** và **NextUI** build với điều kiện `#if defined(NXT_ROM_NXREDUX) && !defined(PLATFORM_DESKTOP)` nên máy chủ này bị bỏ. Socket phiên (`NXT_SESSION_SOCKET`) chỉ trả `STATUS`, không nhận lệnh. Desk 2.0 vì vậy chỉ hiện được bài đang phát.

## Thay đổi cần làm trong Music

1. Trong `upstream/src/nxt_nxredux.c` (và bản trong `overlay/` nếu có), đổi điều kiện đầu file thành `#if !defined(PLATFORM_DESKTOP)` để máy chủ chạy trên cả ba ROM. `NxtNX_tick()` đã được gọi từ `Nxt_tick()` cả khi Music chạy nền, nên không cần thêm chỗ gọi.
2. Âm lượng: `handle()` dùng `SetMusicVolume(0..20)` và `GetMusicVolume()`. Nếu libmsettings của Stock/NextUI không có `SetMusicVolume`, thay bằng hàm âm lượng Music đang dùng trên ROM đó (giữ thang 0..20; Desk gửi 0..20).
3. Đổi chuỗi trạng thái `NxtNX_status()` cho khỏi ghi "NX Redux Home" trên ROM khác (tùy chọn).
4. Giữ đường dẫn mặc định `/tmp/trimui_music/control.sock` (hoặc biến môi trường `NX_MUSIC_SOCKET`). Stock/NextUI không có tiến trình nào khác dùng đường dẫn này; khóa `.lock` sẵn có trong `nxt_nx_server.inc` chặn hai máy chủ chạy cùng lúc.

## Kiểm tra

Trên máy, khi Music đang phát và đã chạy nền:

```sh
ls -l /tmp/trimui_music/control.sock
```

Mở Desk → Nghe nhạc → nguồn Brick: dòng chú thích đổi từ "chỉ xem bài" sang "Phát bằng NXT Retro Music…", A phát/dừng, ←→ chuyển bài, giữ ←→ tua, ↑↓ âm lượng.

Trên PC có thể thử bằng `tools/tests/check_brick_music.py` của Desk (máy chủ giả lập theo đúng giao thức).
