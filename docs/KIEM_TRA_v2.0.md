# Kiểm tra NXT Retro Desk 2.0

Ngày 07/12/2026. Build Brick 20000: ELF ARM64 dùng SDL2 hệ thống, GLIBC 2.17, ba bộ khởi chạy NX Redux / NextUI / Stock, kèm bộ iPhone `bin/tg5040/nxt-desk-ancs` (Go, ARM64). Người dùng đã thử bản 1.9 RC trên Brick Pro + iPhone với NX Redux và Stock.

## Đã kiểm tra trong môi trường build

- **Host UI:** ghép đôi qua MENU/Cài đặt, Calendar, thông báo/ảnh, chọn-xóa nhiều, layout, thứ tự media/cuộc gọi, âm lượng, phổ GPU, chạy nền/mở lại, tự ẩn tab, iPhone (LE/Classic/mã ghép), tua PC/Android.
- **Nhạc Brick (`check_brick_music.py`, mới):**
  - Dịch vụ nhạc NX (NX Redux, hoặc Music có cổng điều khiển): phát/dừng, bài sau/trước, âm lượng gửi đúng thang 0..20 (50% → 11 → 10), giữ ←→ tua tới vị trí ms.
  - Music không có cổng (2.5 trên Stock/NextUI): đọc `STATUS` của socket phiên, tên/ca sĩ/album/bìa từ ID3v2 (UTF-8, UTF-16), độ dài từ khung Xing (04:00), phổ minh họa, ↑↓ đổi âm lượng máy, A không gửi lệnh và không treo.
- **OTA:** giao diện kiểm tra/tải/xác thực cho cả ba ROM, từ chối SHA sai, không tải khi đã mới nhất. Bộ cài thử 24 tình huống (3 ROM × hợp lệ, sai SHA, sai ROM, đường dẫn ra ngoài, symlink, trùng tên, hỏng CRC, thiếu launch.sh) và giữ dữ liệu người dùng.
- **Gói thật:** bộ cài OTA của 1.6 cài được gói 2.0 NX Redux và Stock (`nxt-desk-ancs` ở 0644, `session-launch.sh` tự cấp quyền chạy); bộ cài 2.0 cài được cả ba gói và cấp quyền chạy cho `nxt-desk-ancs`.
- **Bộ iPhone (Go):** các bài thử của 1.9 vẫn qua.

## Chưa kiểm tra / cần thử trên máy thật

- Gói NextUI trên máy thật (đường dẫn `Tools/tg5040/NXT Retro Desk.pak`, ảnh `.media`, Bluetooth của NextUI).
- Nhạc Brick trên Stock/NextUI với NXT Retro Music 2.5.3 thật (đường dẫn socket phiên lấy từ launch.sh của Music: Stock `/tmp/nxt-retro-music-stock-<uid>/session.sock`, NextUI `/tmp/nxt-retro-music-spotify-<uid>.sock`). Điều khiển đầy đủ cần bản Music có cổng điều khiển (`docs/NXT_RETRO_MUSIC_CONG_DIEU_KHIEN.md`).
- Âm lượng 0..20 qua dịch vụ nhạc của NX Redux (lấy theo cách Music xử lý lệnh; chưa đối chiếu với trình phát có sẵn của NX Redux).
- APK và EXE 2.0 chỉ build trên GitHub Actions (môi trường này không có Android SDK, .NET). APK chỉ vào release khi ký đúng khóa trong `APK_CERTIFICATE.txt`.
