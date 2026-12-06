# NXT Retro Desk 2.1 · Test 1 (NX Redux + APK)

Bản thử trước khi phát hành 2.1. **OTA không đẩy bản này**: máy đang dùng 2.0 vẫn thấy "mới nhất". Khi 2.1 chính thức ra, máy cài Test 1 sẽ được mời cập nhật bình thường.

## Cài đặt

- **Brick (NX Redux):** giải nén `NXT_Retro_Desk_v2.1-test1_NXRedux.zip` vào gốc thẻ nhớ, chọn ghi đè. Dữ liệu cũ (ghép đôi, cài đặt, lịch, ảnh) được giữ nguyên.
- **Android:** cài `NXT_Desk_Android_v2.1-test1.apk` đè lên bản 2.0. APK ký cùng khóa với 2.0 nên không cần gỡ bản cũ.
- **PC:** dùng tiếp NXT Desk PC 2.0.
- **iPhone:** không cần cài gì thêm. Nếu Desk báo iPhone chưa nhận lệnh từ chối, vào Cài đặt › Bluetooth › NXT Desk › Quên thiết bị rồi ghép lại để iOS cấp lại quyền thông báo.

## Có gì mới

1. **Android, khi đang chơi game:** banner cuộc gọi hoặc tin nhắn có dòng *Giữ SELECT*. Giữ SELECT khoảng nửa giây để mở bảng nhỏ, dùng ↑↓ để chọn, A để thực hiện, B để đóng.
   - Với cuộc gọi: *Từ chối* (cuộc gọi thường thì từ chối kèm tin nhắn "Mình đang bận, gọi lại sau nhé") hoặc *Tắt chuông điện thoại*.
   - Với tin nhắn: chọn câu trả lời nhanh, như trong app.
2. **iPhone:** từ chối được cuộc gọi trên banner khi chơi game (giữ SELECT) và trên màn hình cuộc gọi trong Desk (nút B *Từ chối*). Nút này chỉ hiện khi iOS cho phép từ chối từ phụ kiện. Tin nhắn iPhone vẫn chỉ để xem.
3. **5 mặt đồng hồ mới** (Desk › Đồng hồ, ←→): Nixie, LCD, Đồng hồ chữ, Bảng thông tin (tự đổi theo máy đang kết nối: Android, iPhone, cả hai hoặc chưa có), Giờ thế giới (↑↓ chọn ô, Y đổi thành phố).
4. **Desk › Ghi chú** (tab mới, nằm sau Tập trung): tạo việc ngay trên Brick.
   - Các mục của một ghi chú: công việc, ngày, giờ làm, nhắc trước (đúng giờ, 5, 15, 30 hoặc 60 phút), lặp lại (hằng ngày hoặc hằng tuần), vị trí (gõ tay, hoặc X để lấy vị trí hiện tại) và ghi chú thêm.
   - Bàn phím trên màn hình gõ được tiếng Việt kiểu Telex (aa → â, dd → đ, s/f/r/x/j để bỏ dấu, z để xóa dấu). SELECT bật hoặc tắt Telex, L1/R1 di chuyển con trỏ, START để xong.
   - Khi tới giờ nhắc: máy rung, đèn nháy cam và hiện bảng nhắc. Bấm A là Xong, B là Báo lại 5 phút. Nếu đang chơi game, banner hiện "Giữ SELECT: xong · báo lại 5 phút".
   - Việc kế tiếp hiện trên các mặt Lịch hẹn (ghi nhãn "Ghi chú"), Hình nền, Lịch âm và Bảng thông tin.
   - Giờ của Brick tự chỉnh theo giờ mạng và giờ điện thoại Android. Có thể tắt ở Cài đặt › Đồng bộ giờ qua mạng.
5. **Thông tin từ điện thoại:**
   - Pin iPhone hiện trên thanh trạng thái và trên mặt Bảng thông tin.
   - Android (APK 2.1) gửi báo thức kế tiếp, trạng thái đang sạc và số cuộc gọi nhỡ chưa xem (lấy từ nhật ký cuộc gọi).
   - Cuộc gọi nhỡ trên iPhone được đếm từ thông báo của iOS.
   - Desk › Tập trung có thêm hai chế độ (←→ để chuyển): **Đếm ngược** (↑↓ chỉnh số phút, X chọn nhanh) và **Bấm giờ** (X để ghi vòng). Cả hai vẫn chạy khi Desk chạy nền.
6. **Hình nền online:** Cài đặt › Hình nền › Tự đổi hình nền, chọn *Theo thời tiết* hoặc *Sáng / chiều / đêm*.
   - Desk dùng ảnh thật từ Wallhaven (đã lọc an toàn, ảnh được đánh giá cao), tối đa 30 ảnh cho mỗi loại trời hoặc mỗi buổi.
   - Ảnh hiện theo thứ tự xáo trộn, hết một lượt mới lặp lại. Danh sách ảnh làm mới mỗi tuần.
   - Ảnh được thu nhỏ vừa màn hình khi tải về. Tổng dung lượng giới hạn khoảng 160 MB, quá thì tự xóa bớt loại lâu không dùng.
   - Ở hàng *Tự đổi hình nền*, bấm A để chọn nhịp đổi ảnh: 15, 30 hoặc 60 phút, hoặc chỉ đổi khi thời tiết hay buổi thay đổi.
   - Khi chưa có mạng, Desk dùng cảnh có sẵn như trước.

## Nhờ thử giúp

- Đang chơi game (cả RetroArch lẫn app/port), gọi điện tới máy Android: giữ SELECT có mở được bảng không? ↑↓, A, B có hoạt động không? Sau khi đóng bảng, game có bị kẹt nút nào không?
- Làm lại như trên với tin nhắn Zalo hoặc Messenger trên Android: chọn câu trả lời nhanh và gửi.
- iPhone gọi tới: bấm B trong Desk, rồi thử giữ SELECT khi đang chơi game. Cuộc gọi trên iPhone có bị từ chối không?
- Tạo ghi chú nhắc trước 5 phút, rồi vào chơi game chờ tới giờ: có rung, nháy đèn và hiện banner không?
- Bảng thông tin khi chỉ kết nối Android, chỉ iPhone, cả hai và không kết nối gì.
- Bật tự đổi hình nền *Theo thời tiết* khi có Wi-Fi: vài phút sau có ảnh thật không? Mỗi lần đổi có trùng ảnh không?

## Giới hạn đã biết

- Bảng chọn khi đang chơi game vẽ bằng lớp thông báo của NX Redux. Nếu hệ thống hiện chậm khi đổi lựa chọn, hãy ghi lại tên game hoặc app.
- Lần bấm SELECT đầu tiên game vẫn nhận được. Desk chỉ giữ phím sau khoảng nửa giây giữ SELECT.
- Desk không phát âm thanh khi nhắc việc. Máy chỉ rung, nháy đèn và hiện banner.
