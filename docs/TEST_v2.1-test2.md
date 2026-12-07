# NXT Retro Desk 2.1 · Test 2 (NX Redux + APK)

Bản thử thứ hai của 2.1. **OTA không đẩy bản này**: máy đang dùng 2.0 hoặc Test 1 vẫn thấy "mới nhất". Khi 2.1 chính thức ra, máy cài bản thử sẽ được mời cập nhật bình thường.

## Cài đặt

- **Brick (NX Redux):** giải nén `NXT_Retro_Desk_v2.1-test2_NXRedux.zip` vào gốc thẻ nhớ, chọn ghi đè. Cài đặt, ghi chú và dữ liệu cũ vẫn giữ nguyên.
- **Android:** cài `NXT_Desk_Android_v2.1-test2.apk` đè lên bản cũ (ký cùng khóa với 2.0).
- **PC:** dùng tiếp NXT Desk PC 2.0.

## Thay đổi so với Test 1

### Đồng hồ mượt hơn

- **Sửa lỗi giây trên các mặt mới cứ 4–5 giây mới nhảy.** Các chữ số chạy theo giây giờ được vẽ thẳng bằng GPU mỗi khung hình. Brick chỉ vẽ lại cả màn hình một lần mỗi phút, không còn vẽ và tải lại cả màn hình mỗi giây như trước.
- **Lật số:** thẻ to hơn và lật thật: nửa trên gập xuống, nửa dưới mở ra. Thêm thẻ giây nhỏ cũng lật từng giây.
- **Nixie:** đổi số thì số cũ mờ dần, số mới sáng lên như bóng đèn thật. Dấu hai chấm là đèn neon nhấp nháy. Các ống đặt trên đế gỗ.
- **LCD:** làm lại kiểu đồng hồ Casio, có mặt kính, nút bấm hai bên và các vạch số mờ phía sau.
- **LED retro:** số to hơn, có các vạch LED mờ phía sau.
- **Vòng sáng:** vạch giây sáng dần từng vạch, hết vòng thì tắt dần.
- **Giờ thế giới:** làm lại hẳn.
  - Bên trái là giờ tại chỗ bạn, có giây.
  - Bên phải là 3 thành phố. Mỗi thành phố có mặt kim nhỏ (trắng ban ngày, xanh ban đêm), giờ lớn, chênh lệch giờ và thanh ngày/đêm 24 giờ.
  - ↑↓ chọn ô, Y đổi thành phố.
- **Đồng hồ chữ:** các dòng chữ dàn đều như bảng chữ. Mỗi phút lẻ sáng thêm một đèn ở góc.
- **Bảng thông tin:** các ô nền tối, chữ dễ đọc trên mọi hình nền.

### Nền của các mặt đồng hồ

- Các mặt kiểu "đồ vật" có nền riêng, không còn bị phủ lớp xám:
  - Kim cổ điển: gỗ óc chó.
  - Lật số: xám đá.
  - LED: đen ánh màu nhấn.
  - Nixie: nâu hổ phách.
  - LCD: thép.
  - Đồng hồ chữ: đen mực.
  - Giờ thế giới: trời đêm có sao.
- Các mặt Hình nền, Vòng sáng, Lịch âm, Lịch hẹn và Bảng thông tin dùng hình nền của bạn như trước.
- Thời tiết vẫn dùng ảnh thật theo trời. Các mục khác theo tùy chọn "Hình mờ".

### Tin nhắn nhanh của bạn

- **Cài đặt › Tin nhắn nhanh:** thêm, sửa, xóa câu bằng bàn phím Telex. Câu của bạn đứng đầu danh sách ở mọi chỗ có trả lời nhanh.
- **Android, khi đang chơi game:** giữ SELECT lúc có cuộc gọi điện thoại để chọn câu gửi SMS kèm khi từ chối. Danh sách gồm câu của bạn, rồi các câu có sẵn:
  - "Mình đang bận…"
  - "Mình đang chơi game…"
  - "Mình đang lái xe…"
  - "Mình đang họp…"
  - "Mình sẽ gọi lại sau 30 phút"
  - Cuối danh sách có thêm "Chỉ từ chối, không nhắn" và "Tắt chuông".
- **Trong Desk:** màn hình cuộc gọi Android có thêm nút **X · Từ chối + nhắn**, mở cùng danh sách đó.

### Mục PC

- **Tự toàn màn hình khi không bấm**, giống Desk. Thời gian chờ chỉnh ở Cài đặt › Tự ẩn thanh tab. Thanh trên được thay bằng tên PC và giờ; bấm nút bất kỳ để hiện lại.
- Khi PC đang kết nối, mục PC không còn tự tối màn hình.
- **Tổng quan làm lại:**
  - FPS lớn, kèm 1% low, trung bình, mục tiêu và số phút của phiên chơi.
  - Biểu đồ to hơn.
  - CPU và GPU có đồng hồ nhiệt độ dạng vòng cung, đổi màu khi nóng, kèm tải, xung và công suất.
  - RAM, VRAM, ping và mạng nằm ở hàng dưới.
- Chi tiết và Điều khiển được căn giữa cho đều màn hình.

### Bàn phím

- Bàn phím Telex nay dùng chung cho Ghi chú và Tin nhắn nhanh.
- Có bộ đếm số ký tự.
- MENU để bỏ thay đổi, START để xong.

## Nhờ thử giúp

1. Để từng mặt đồng hồ chạy vài phút:
   - Giây có nhảy đều từng giây không?
   - Lật số có lật mượt không?
   - Nixie có chuyển số êm không?
   - Máy có nóng hơn bản 2.0 không?
2. Chuyển qua lại giữa các mặt và các tab, rồi vào game và ra lại: số trên đồng hồ có hiện đúng không?
3. Tạo 1–2 câu trong Tin nhắn nhanh. Sau đó gọi tới máy Android:
   - Trong Desk: bấm X rồi chọn câu. Người gọi có nhận được SMS không?
   - Đang chơi game: giữ SELECT, chọn câu, bấm A.
4. Vào mục PC khi PC đang kết nối, để yên khoảng 10 giây: có chuyển toàn màn hình không? Bấm một nút có hiện lại thanh trên không?
