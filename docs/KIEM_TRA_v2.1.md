# Kiểm tra NXT Retro Desk 2.1

Ngày 07/12/2026. Build Brick 21000: ELF ARM64 dùng SDL2 hệ thống, ba bộ khởi chạy NX Redux / NextUI / Stock, kèm bộ iPhone `bin/tg5040/nxt-desk-ancs` (Go, ARM64, `2.1-21000`). Người dùng đã thử các bản 2.1 Test 1–5 trên Brick NX Redux với Android và iPhone.

## Đã kiểm tra trong môi trường build

- **Host UI (các bài thử cũ của 2.0 vẫn qua):** ghép đôi, Calendar, thông báo/ảnh, chọn-xóa nhiều, layout, thứ tự media/cuộc gọi, âm lượng, chạy nền/mở lại, tự ẩn tab, iPhone (LE/Classic/mã ghép), OTA.
- **Giữ SELECT (`check_bgact.py`):** dòng gợi ý trên banner, bảng trả lời nhanh, từ chối cuộc gọi iPhone qua ANCS (Perform Notification Action), pin iPhone.
- **Ghi chú (`check_notes.py`):** bàn phím Telex, lưu ghi chú, bảng nhắc, báo lại, mở lại ghi chú đã qua giờ không nhắc lại, banner trong game, các mặt hiện việc kế tiếp.
- **Telex (`check_telex.c`):** 33 trường hợp gõ dấu.
- **Tin nhắn nhanh (`check_replies.py`):** câu tự tạo lưu vào `replies.json`, đứng đầu danh sách; nút X trên màn hình cuộc gọi; bảng giữ SELECT gửi kèm SMS.
- **Ảnh online (`check_photopool.py`):** hàng đợi tải, giữ tối đa 30 ảnh mỗi loại, đổi nền khi ảnh đầu tiên về. Từ khóa thời tiết đã thử trên Wallhaven (mỗi loại hơn 100 ảnh).
- **Đồng hồ:** chữ số GPU cho Lật số, Nixie, LCD, LED, Vòng sáng và giây của Giờ thế giới; vẽ phần tĩnh của Nixie/LCD từ bộ nhớ đệm (khoảng 1,3–1,8 ms mỗi lần trên host). Chọn thành phố và giờ mùa hè cho 33 thành phố.
- **Ngôn ngữ (`check_intl.py`):** thông báo tiếng Thái, Hàn, Trung, Nhật và emoji trong banner, banner trong game, danh sách và chi tiết; chữ Trung/Nhật/Thái dài xuống dòng trong khung.
- **Bộ iPhone (Go):** `go vet`, các bài thử của 2.0 vẫn qua; lệnh từ chối cuộc gọi; tra icon App Store (VN rồi US).
- **Build thiết bị:** build chéo ARM64 không lỗi.

## Chưa kiểm tra / cần thử trên máy thật

- Gói NextUI và Stock của 2.1 trên máy thật (các bản thử 2.1 chỉ phát cho NX Redux). Mã nguồn dùng chung, bộ khởi chạy giữ như 2.0.
- Bảng giữ SELECT trên NextUI/Stock: chỉ hiện trong app NXT tương thích, như banner của 2.0.
- APK và EXE 2.1 chỉ build trên GitHub Actions (môi trường này không có Android SDK, .NET). APK chỉ vào release khi ký đúng khóa trong `APK_CERTIFICATE.txt`.
- Cổng điều khiển của NXT Retro Music trên Stock/NextUI: chờ bản Music 2.5.4.
