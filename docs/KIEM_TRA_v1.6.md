# Kiểm tra NXT Retro Desk 1.6 Public

Bản sửa Stock: đúng thư mục `Apps/Nxt_Retro_Desk/`, build Brick 16001; đã kiểm tra lại bộ cài OTA và phiên chạy nền.

Ngày 03/12/2026. Đã build EXE Windows x64 self-contained, APK Android 8+ và ELF ARM64 dùng SDL2 hệ thống, GLIBC 2.17, hai bộ khởi chạy NX Redux và Stock.

- 11 Android unit tests qua; assembleRelease và lintRelease thành công. Gồm tên người gọi Messenger từ Person/chi tiết/body, nhãn cuộc gọi chung, tin nhắn không bị nhận nhầm là cuộc gọi và ngày Calendar theo múi giờ Việt Nam.
- 12 nhóm kiểm tra host qua: ghép đôi, Calendar, thông báo/ảnh, chọn-xóa nhiều, layout, thứ tự media/cuộc gọi, âm lượng, phổ GPU, chạy nền/mở lại và cập nhật tên người gọi muộn trên OSD.
- 16 tình huống cài/từ chối OTA trên cả hai ROM: đúng gói, sai SHA-256/ROM, ZIP hỏng, đường dẫn ra ngoài, symlink, tên trùng, thiếu launcher; bảo toàn app cũ và dữ liệu người dùng.
- 4 kiểm tra OTA qua HTTP thật tại localhost: hai ROM tải đúng gói hơn 20 MiB, trạng thái đã mới nhất, sai SHA bị xóa; xem ảnh giao diện Thông tin/Donate/QR/OTA.
- Tự ẩn tab: Tắt/5/10/15/30/60 giây; bao gồm Nghe nhạc, giữ phổ GPU, nút đánh thức, không ẩn khi mở sheet và lưu cấu hình.
- APK giữ cùng chứng chỉ ký bộ 1.5 Test. Kiểm tra phiên bản, PE/ELF, CRC ZIP, quyền executable và từng thành phần trong gói Full.

Giới hạn: đây là kiểm tra phần mềm/host, không có Brick Stock/NX Redux, Windows hay điện thoại thật trong môi trường build. Chưa xác nhận cuộc gọi Messenger thực tế trên bản 1.6. Không dùng số RAM/CPU host để kết luận nhiệt độ hoặc FPS của Brick. Stock không bảo đảm banner trong mọi game; FPS và cảm biến phụ thuộc hệ thống nguồn.
