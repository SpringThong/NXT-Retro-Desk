# NXT Retro Desk 2.1.1 · Test 1 (NX Redux · Smart Pro S)

Bản thử đầu tiên chạy trên **TrimUI Smart Pro S với NX Redux**. Cùng một gói dùng được cho Brick, Brick Pro và Smart Pro S: Desk tự nhận máy khi mở. **APK và EXE giữ nguyên 2.1.** OTA không đẩy bản thử này.

## Cài đặt

1. Trên Smart Pro S đang chạy NX Redux: nếu đã có Desk, mở app, bấm B rồi chọn **Tắt hẳn**.
2. Giải nén `NXT_Retro_Desk_v2.1.1-test1_NXRedux.zip` vào gốc thẻ nhớ, chọn ghi đè.
3. Kiểm tra có thư mục `Tools/NXT Retro Desk.pak/` và file `launch.sh` bên trong.
4. Mở **Tools → NXT Retro Desk**.

## Thay đổi so với 2.1

- **Màn hình đúng 1280×720 của Smart Pro S.**
  - Giao diện vẽ trực tiếp ở 1280×720, không lấy khung của Brick rồi kéo giãn.
  - Cỡ chữ và chi tiết tính theo chiều cao màn hình. Các màn trải hết chiều ngang 16:9: Home, các mặt đồng hồ, Thời tiết, Nghe nhạc, Tập trung, Ghi chú, Thông báo, PC, bàn phím, bảng cài đặt.
  - Mặt Kim cổ điển canh giữa cả mặt đồng hồ lẫn ngày tháng.
  - Banner trong game nằm giữa màn hình, rộng tối đa khoảng 1056 điểm ảnh.
  - Trên Brick mọi thứ giữ nguyên như 2.1.
- **Phần cứng Smart Pro S.**
  - Đèn báo dùng vòng đèn hai cần analog và logo (Brick dùng đèn hai bên và F1/F2).
  - Rung dùng motor của Smart Pro S.
  - Nút tăng/giảm âm lượng chỉnh âm lượng như trên Brick. Cần analog trái điều khiển như D-pad.
- **Tên máy trong giao diện.** Trên Smart Pro S, Desk ghi "Smart Pro S" thay cho "Brick" (nguồn nhạc, ping PC, ghi chú, ghép đôi, màn Thông tin).

## Chưa kiểm tra / giới hạn

- Mình chưa có Smart Pro S để chạy thật. Bản này được thử bằng bộ giả lập 1280×720 và build cho chip ARM64 (cần `libSDL2` của máy và glibc 2.17 trở lên, NX Redux có sẵn).
- Màn cảm ứng chưa dùng.
- Nút HOME thuộc NX Redux (mở menu nhanh của ROM), Desk không dùng.
- iPhone (Bluetooth LE) dùng cùng bộ ghép như Brick, chưa thử trên chip Bluetooth của Smart Pro S.

## Nhờ thử giúp

1. Mở Desk: màn có lấp đầy 16:9, chữ có rõ, có bị lệch hay cắt chữ chỗ nào không?
2. Thử nút: D-pad, cần analog trái, A/B/X/Y, L1/R1, SELECT, START, MENU, tăng/giảm âm lượng.
3. Ghép Android hoặc PC, nhận thông báo: đèn và rung có chạy không?
4. Chạy nền rồi vào game: banner có hiện giữa màn hình không? Giữ SELECT có mở bảng chọn không?
5. Nếu Desk không mở được hoặc thoát ngay, gửi mình file `NXT_Desk_Log.txt` trong `Tools/NXT Retro Desk.pak/`.
