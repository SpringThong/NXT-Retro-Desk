# NXT Retro Desk 2.1 · Test 4 (NX Redux)

Bản Test 3 cộng thêm phần sửa ảnh thời tiết online. **APK giữ nguyên Test 2.** OTA không đẩy bản thử này.

## Cài đặt

Giải nén `NXT_Retro_Desk_v2.1-test4_NXRedux.zip` vào gốc thẻ nhớ, chọn ghi đè.

## Thay đổi so với Test 3

- **Ảnh thời tiết online cho mọi tỉnh và cho "Vị trí hiện tại".**
  - Lỗi cũ: từ khóa tìm ảnh quá dài nên Wallhaven trả về 0 ảnh cho hầu hết các kiểu trời (u ám, mưa, có mây…). Desk vì thế dùng ảnh có sẵn. Riêng kiểu trời lạnh và sương như ở Sapa vẫn tìm được ảnh.
  - Giờ mỗi kiểu trời dùng từ khóa ngắn, đã thử trên Wallhaven: mỗi kiểu có từ hơn 100 đến hàng nghìn ảnh.
  - Chọn ảnh được yêu thích nhiều nhất, mỗi tuần lấy sang trang khác để ảnh thay đổi.
- **Ảnh hiện nhanh hơn:**
  - Desk tải mỗi lần vài ảnh cho từng kiểu trời, nên tỉnh nào bạn mở cũng sớm có ảnh.
  - Kiểu trời chưa có ảnh nào được tải trước.
  - Tải xong ảnh đầu tiên là nền tự đổi luôn, không cần chuyển tab.
- **Mỗi kiểu trời giữ tối đa 30 ảnh.** Khi làm mới hằng tuần, ảnh cũ nhất được thay dần. Tổng dung lượng vẫn giới hạn khoảng 160 MB.
- **Hình nền tự đổi** ("Theo thời tiết", "Sáng / chiều / đêm") cũng dùng bộ từ khóa mới.

## Nhờ thử giúp

1. Kết nối Wi-Fi, vào Desk › Thời tiết rồi chuyển qua vài tỉnh (←→) có kiểu trời khác nhau. Sau khoảng nửa phút đến một phút, nền có chuyển sang ảnh thật không?
2. Thử với "Vị trí hiện tại" (cần mở NXT Desk trên Android để gửi GPS).
