## NXT Retro Desk 2.1

Bản chính thức cho TrimUI Brick / Brick Pro với **NX Redux, NextUI và Stock**, kèm app Windows và Android 2.1.

### Chọn gói

| ROM | Gói trọn bộ | Chỉ app Brick | Thư mục trên thẻ |
|---|---|---|---|
| NX Redux | `NXT_Retro_Desk_v2.1_Full_NXRedux.zip` | `NXT_Retro_Desk_v2.1_NXRedux.zip` | `Tools/NXT Retro Desk.pak/` |
| NextUI | `NXT_Retro_Desk_v2.1_Full_NextUI.zip` | `NXT_Retro_Desk_v2.1_NextUI.zip` | `Tools/tg5040/NXT Retro Desk.pak/` |
| Stock | `NXT_Retro_Desk_v2.1_Full_Stock.zip` | `NXT_Retro_Desk_v2.1_Stock.zip` | `Apps/Nxt_Retro_Desk/` |

Máy đang dùng 1.6, 1.9, 2.0 hoặc các bản thử 2.1 cập nhật được bằng **Cài đặt → Cập nhật OTA**. Cài mới thì giải nén vào gốc thẻ và chép đè. Cài đặt, ghép đôi và lịch sử được giữ nguyên.

### Có gì mới

**Thao tác khi đang chơi game (giữ SELECT)**
- Banner cuộc gọi, tin nhắn hoặc nhắc việc có dòng *Giữ SELECT*. Giữ SELECT khoảng nửa giây để mở bảng chọn: ↑↓ chọn, A thực hiện, B đóng.
- Android: từ chối cuộc gọi kèm SMS (chọn câu), tắt chuông, hoặc trả lời nhanh tin nhắn.
- iPhone: từ chối cuộc gọi khi iOS cho phép. Màn hình cuộc gọi trong Desk cũng có nút B *Từ chối*. Tin nhắn iPhone vẫn chỉ để xem.

**Tin nhắn nhanh của bạn**
- Cài đặt › Tin nhắn nhanh: thêm, sửa, xóa câu bằng bàn phím trên màn hình (gõ Telex). Câu của bạn đứng đầu ở mọi chỗ có trả lời nhanh.
- Màn hình cuộc gọi Android có nút **X · Từ chối + nhắn**.

**Đồng hồ**
- 5 mặt mới: Nixie, LCD, Đồng hồ chữ, Bảng thông tin và Giờ thế giới (33 thành phố, tự tính giờ mùa hè, Y để đổi thành phố).
- Giây chạy mượt từng giây trên mọi mặt (vẽ bằng GPU). Lật số to hơn và lật thật, Nixie chuyển số mờ dần như bóng đèn.
- Mặt kiểu đồ vật có nền riêng (gỗ, đá, thép, hổ phách, trời đêm…). Các mặt còn lại dùng hình nền của bạn.

**Ghi chú và nhắc việc**
- Tab mới Desk › Ghi chú: công việc, ngày giờ, nhắc trước, lặp lại hằng ngày/tuần, vị trí và ghi chú thêm.
- Tới giờ: máy rung, đèn nháy và hiện bảng nhắc (A xong, B báo lại 5 phút), kể cả khi đang chơi game.
- Giờ của Brick tự chỉnh theo giờ mạng và giờ điện thoại Android.

**Thông tin từ điện thoại và Tập trung**
- Pin iPhone trên thanh trạng thái. Android gửi báo thức kế tiếp, trạng thái sạc và số cuộc gọi nhỡ.
- Desk › Tập trung có thêm **Đếm ngược** và **Bấm giờ**, vẫn chạy khi Desk chạy nền.

**Hình nền online**
- Cài đặt › Hình nền › Tự đổi hình nền: *Theo thời tiết* hoặc *Sáng / chiều / đêm*, ảnh thật từ Wallhaven (đã lọc an toàn). Mục Thời tiết dùng ảnh thật cho mọi tỉnh và cho vị trí hiện tại.

**Mục PC**
- Tự toàn màn hình khi không bấm. Tổng quan làm lại: FPS lớn, biểu đồ, đồng hồ nhiệt độ CPU/GPU.

**Thông báo nhiều ngôn ngữ**
- Emoji hiện thành icon (font Noto Emoji, đơn sắc).
- Chữ Trung, Nhật, Thái xuống dòng gọn trong khung; dấu thanh tiếng Thái nằm đúng chỗ.
- App iPhone chưa có logo sẵn được lấy icon từ App Store (cần Wi-Fi).

### Lưu ý

- **Android:** APK 2.1 cài đè lên 2.0 và các bản thử (cùng khóa ký). Báo thức kế tiếp, trạng thái sạc, số cuộc gọi nhỡ và giờ điện thoại chỉ có khi dùng APK 2.1.
- **PC:** EXE 2.0 vẫn dùng được. EXE 2.1 chỉ đổi số phiên bản.
- **iPhone:** nếu Desk báo iPhone chưa nhận lệnh từ chối, vào Cài đặt › Bluetooth trên iPhone › Quên thiết bị Brick rồi ghép lại qua nRF Connect.
- **NextUI / Stock:** banner và bảng giữ SELECT khi chơi game hiện đầy đủ trên NX Redux. Trên NextUI và Stock chỉ hiện trong các app NXT tương thích.

Hướng dẫn đầy đủ: `HUONG_DAN_v2.1.md`. Kiểm tra file bằng `SHA256SUMS.txt`.
