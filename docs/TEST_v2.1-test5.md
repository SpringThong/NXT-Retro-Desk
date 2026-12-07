# NXT Retro Desk 2.1 · Test 5 (NX Redux)

Bản Test 4 cộng thêm phần sửa hiển thị thông báo: emoji, tiếng Thái, Trung, Nhật, Hàn và icon app iPhone. **APK giữ nguyên Test 2.** OTA không đẩy bản thử này.

## Cài đặt

Giải nén `NXT_Retro_Desk_v2.1-test5_NXRedux.zip` vào gốc thẻ nhớ, chọn ghi đè.

## Thay đổi so với Test 4

- **Emoji hiện thành icon.**
  - Lỗi cũ: Desk không có font emoji nên 😆 👍 ❤️ 🍜… hiện thành ô vuông.
  - Giờ Desk kèm font Noto Emoji, emoji hiện dạng nét đơn sắc theo màu chữ.
  - Ký tự ẩn đi kèm emoji (màu da, biến thể) không còn hiện thành ô thừa.
  - Emoji ghép như 👨‍👩‍👧 hiện thành từng người riêng lẻ.
- **Chữ Trung, Nhật xuống dòng đúng.**
  - Lỗi cũ: Desk chỉ xuống dòng ở dấu cách. Tiếng Trung, Nhật không có dấu cách nên cả tin nhắn nằm trên một dòng và tràn ra ngoài khung (banner, banner trong game, chi tiết thông báo).
  - Giờ chữ Trung, Nhật xuống dòng giữa hai chữ bất kỳ. Dấu câu như 、。！？ không bị đẩy xuống đầu dòng.
- **Tiếng Thái.**
  - Dấu thanh nằm trên nguyên âm trên, không còn đè lên nhau.
  - Câu dài không có dấu cách xuống dòng ở đầu âm tiết, không tràn khung.
- **Tiếng Hàn** vẫn xuống dòng ở dấu cách như bình thường.
- **Tin nhắn dài bị cắt giữa chữ** (Thái, Trung, Nhật, Hàn, emoji) không còn hiện ký tự rác ở cuối.
- **Icon app iPhone.**
  - App chưa có logo sẵn được tìm icon trên App Store Việt Nam. Nếu không có ở đó, Desk tìm tiếp ở App Store Mỹ.
  - Cần Brick có Wi-Fi. Icon được lưu lại, lần sau không cần mạng.

## Nhờ thử giúp

1. Gửi tới điện thoại vài tin nhắn có emoji và chữ Thái, Trung, Nhật, Hàn. Xem ở banner, banner trong game và trong mục Thông báo.
2. Gửi một tin nhắn tiếng Trung hoặc Nhật thật dài. Mở chi tiết: chữ có xuống dòng gọn trong khung không?
3. iPhone: nhận thông báo từ một app ít phổ biến (ngân hàng, Shopee, Grab…) khi Brick đang có Wi-Fi. Sau vài giây icon có hiện không?
4. Nếu vẫn thấy ô vuông hay chữ lỗi, chụp màn hình gửi mình kèm tên app.
