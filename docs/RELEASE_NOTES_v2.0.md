## NXT Retro Desk 2.0

Bản chính thức cho TrimUI Brick / Brick Pro với **NX Redux, NextUI và Stock**, kèm app Windows và Android 2.0.

### Chọn gói

| ROM | Gói trọn bộ | Chỉ app Brick | Thư mục trên thẻ |
|---|---|---|---|
| NX Redux | `NXT_Retro_Desk_v2.0_Full_NXRedux.zip` | `NXT_Retro_Desk_v2.0_NXRedux.zip` | `Tools/NXT Retro Desk.pak/` |
| NextUI | `NXT_Retro_Desk_v2.0_Full_NextUI.zip` | `NXT_Retro_Desk_v2.0_NextUI.zip` | `Tools/tg5040/NXT Retro Desk.pak/` |
| Stock | `NXT_Retro_Desk_v2.0_Full_Stock.zip` | `NXT_Retro_Desk_v2.0_Stock.zip` | `Apps/Nxt_Retro_Desk/` |

Thoát hẳn Desk cũ, giải nén vào gốc thẻ, chép đè. NX Redux/Stock đang dùng 1.6 có thể cập nhật bằng **Cài đặt → Cập nhật OTA**.

### Có gì mới

- **iPhone / iPad qua Bluetooth LE**: thông báo, cuộc gọi, điều khiển nhạc, ảnh bìa từ iTunes. Ghép lần đầu bằng app **nRF Connect for Mobile** (miễn phí trên App Store).
- **Gói NextUI** mới; OTA cho cả ba ROM.
- **Kết nối thiết bị** gộp Android · iPhone / iPad · PC; thanh trạng thái luôn hiện iOS · PC · Android.
- Thông báo Android/PC có logo app và tên người gửi lên đầu, giống iPhone.
- **Tua nhạc** cho mọi nguồn: giữ ←/→. PC/Android cần EXE/APK 2.0.
- **Nhạc Brick trên Stock/NextUI**: hiện bài NXT Retro Music đang phát và chỉnh âm lượng máy; điều khiển đầy đủ khi bản Music có cổng điều khiển như trên NX Redux.

### Lưu ý Android

APK 2.0 dùng **khóa ký mới**. Điện thoại đang có NXT Desk 1.6 hoặc cũ hơn: gỡ app cũ trước, cài 2.0 rồi ghép đôi lại với Brick. Các bản sau cài đè được. Chứng chỉ ghi trong `APK_CERTIFICATE.txt`.

### Lưu ý iPhone

iPhone chỉ giữ một ghép đôi cho mỗi Brick. Khi chuyển từ Desk sang app khác dùng Bluetooth của Brick với iPhone (ví dụ NXT Retro GamePad), hãy **Quên thiết bị** Brick trong Cài đặt › Bluetooth của iPhone rồi mới kết nối lại; quay về Desk thì quên lần nữa và ghép lại qua nRF Connect.

Hướng dẫn đầy đủ: `HUONG_DAN_v2.0.md`. Kiểm tra file bằng `SHA256SUMS.txt`.
