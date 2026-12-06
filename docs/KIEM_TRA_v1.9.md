# Kiểm tra NXT Retro Desk 1.9 Public (RC)

Ngày 06/12/2026. Build Brick 19000: ELF ARM64 dùng SDL2 hệ thống, GLIBC 2.17, hai bộ khởi chạy NX Redux và Stock, kèm bộ iPhone `bin/tg5040/nxt-desk-ancs` (Go, ARM64).

## Đã kiểm tra trong môi trường build

- **Host UI (14 nhóm):** ghép đôi qua MENU/Cài đặt, Calendar, thông báo/ảnh, chọn-xóa nhiều, layout, thứ tự media/cuộc gọi, âm lượng, phổ GPU, chạy nền/mở lại, tự ẩn tab, OTA install, giao diện public, và mới:
  - `check_media.py`: PC và Android đều nhận play/pause, chuyển bài, âm lượng và **giữ trái/phải để tua** (`op:"seek"` chỉ gửi khi bộ nhận báo `seek:true`).
  - `check_iphone.py`: iPhone nối LE hiện online, nối Classic bị đánh dấu cần ghép lại, mã ghép mở bảng iPhone, thông báo iPhone dùng logo Messenger có sẵn, Kết nối thiết bị → iPhone.
  - `check_background.py`: thông báo nổi khi chạy nền dùng icon thật của app khi app không có logo sẵn.
- **Bộ iPhone (Go) trên BlueZ giả qua D-Bus riêng:** ghép trong cửa sổ ghép, mã xác nhận, đăng ký ANCS, đọc nội dung, cuộc gọi, xóa, nối lại, nhạc AMS và lệnh nút, tên app không có trong danh sách, BlueZ khởi động lại; **nối Classic không đăng ký và không gửi yêu cầu nào**; **quên iPhone** xóa ghép đôi và file; "Already notifying" được coi là đã đăng ký.
- **Bluetooth thường (BR/EDR):** tắt chỉ trong cửa sổ ghép; bật lại khi ghép xong mà không tắt nguồn bộ Bluetooth (giữ liên kết LE); file đánh dấu giúp bật lại nếu Desk/bộ iPhone bị tắt giữa chừng; không đụng tới máy nào chưa từng bị Desk tắt BR/EDR.
- **OTA từ 1.6:** bộ cài của 1.6 cài được gói 1.9 cho cả hai ROM, giữ bản cũ ở thư mục backup. Bộ cài 1.6 để `nxt-desk-ancs` ở quyền 0644; `session-launch.sh` và app tự `chmod 755` trước khi chạy.
- Ảnh chụp màn hình host: Kết nối thiết bị, bảng iPhone (chưa ghép, đang ghép, mã ghép, Classic), Wi-Fi, danh sách/banner thông báo, cuộc gọi Android dùng logo Điện thoại, Nghe nhạc nguồn iPhone có ảnh bìa và phổ minh họa, thanh trạng thái iOS · PC · Android.

## Chưa kiểm tra / cần thử trên máy thật

- Toàn bộ trên Brick thật (NX Redux, Stock), iPhone thật và iPad. Trước đó công cụ NXT iPhone Probe đã xác nhận trên Brick Pro + iPhone: nối qua BLE nhận thông báo mới, nội dung, nhạc, lệnh nhạc; nối qua Classic thì không.
- Ảnh bìa iPhone gọi iTunes Search thật (môi trường build không có mạng).
- App Android và Windows 1.9 **chưa build** ở đây (không có Android SDK, .NET): thay đổi gồm lệnh tua, cờ `seek` và số phiên bản. Build bằng workflow GitHub Actions `build` hoặc máy của người giữ dự án, giữ khóa ký APK cũ.
- `check_http.py` cần build riêng `http-client` (không đổi so với 1.6).
- Stock trên máy thử hiện chưa bật được Bluetooth, nên iPhone trên Stock chưa thử.

Giới hạn đã biết: iOS không hiện phụ kiện chỉ có BLE trong Cài đặt, nên lần ghép đầu cần app nRF Connect. Phổ nguồn iPhone là minh họa vì âm thanh không đi qua Brick. Tua iPhone theo bước của app nhạc trên iPhone.
