# NXT Retro Desk 2.0

Ứng dụng kết nối Windows / Android / iPhone với TrimUI Brick / Brick Pro. Có ba bộ cài **NX Redux**, **NextUI** và **Stock**, cập nhật OTA ngay trên máy.

Tác giả: **Nguyễn Xuân Thông (Spring Thông)**.

## Tải ứng dụng

[Tải bản mới nhất trên GitHub Releases](https://github.com/SpringThong/NXT-Retro-Desk/releases/latest).

| ROM | Gói trọn bộ (app Brick + EXE + APK + mã nguồn + hướng dẫn) | Thư mục trên thẻ |
|---|---|---|
| NX Redux | `NXT_Retro_Desk_v2.0_Full_NXRedux.zip` | `Tools/NXT Retro Desk.pak/` |
| NextUI | `NXT_Retro_Desk_v2.0_Full_NextUI.zip` | `Tools/tg5040/NXT Retro Desk.pak/` |
| Stock | `NXT_Retro_Desk_v2.0_Full_Stock.zip` | `Apps/Nxt_Retro_Desk/` |

Trong Assets còn có file cài Brick, Windows (EXE) và Android (APK) riêng.

## Điểm mới 2.0

- **Bản chính thức cho ba ROM**, thêm gói **NextUI**. OTA chọn đúng gói theo ROM đang dùng; NX Redux/Stock từ 1.6, 1.9 cập nhật thẳng lên 2.0.
- **Nhạc trên Brick cho Stock / NextUI**: Desk hiện bài NXT Retro Music đang phát (tên, ca sĩ, bìa, thời gian) và chỉnh âm lượng máy. Phát/dừng, chuyển bài, tua dùng cổng điều khiển của NXT Retro Music như trên NX Redux; Desk tự dùng khi bản Music có cổng này.
- Sửa âm lượng nhạc Brick qua dịch vụ nhạc: dùng đúng 20 nấc của ROM.
- **Tua nhạc PC/Android** trong EXE/APK 2.0 (giữ ←/→ trong Nghe nhạc).
- Hướng dẫn iPhone đầy đủ: app nRF Connect để ghép lần đầu và cách chuyển qua lại với app Bluetooth khác như NXT Retro GamePad.

## Cũng có trong 2.0 (từ bản thử 1.9)

- **iPhone / iPad qua Bluetooth LE**: thông báo, cuộc gọi và điều khiển nhạc (ANCS/AMS). Ghép một lần bằng app nRF Connect (iOS không hiện phụ kiện BLE trong Cài đặt); trong lúc ghép Brick tạm tắt Bluetooth thường, ghép xong bật lại ngay để tay cầm/tai nghe dùng song song. Desk nhận ra khi iPhone lỡ nối qua Bluetooth thường và hướng dẫn ghép lại.
- **Kết nối thiết bị**: một danh sách Android · iPhone · PC trong MENU/Cài đặt; thanh trạng thái luôn hiện iOS · PC · Android (chấm màu = đã kết nối).
- **Thông báo Android/PC giống iPhone**: logo màu của app (Zalo, Messenger, Facebook, Gmail…) và tên người gửi lên đầu, cho cả banner, danh sách, cuộc gọi và thông báo nổi.
- **Nhạc iPhone**: ảnh bìa tìm theo tên bài/ca sĩ trên iTunes (cần Wi-Fi), phổ minh họa theo trạng thái phát.
- **Tua nhạc mọi nguồn**: giữ ←/→ trong Nghe nhạc. Android/PC cần EXE/APK 1.9 trở lên; iPhone tua theo bước của app.
- Cập nhật OTA từ 1.6.

## Điểm mới 1.6

- Public cho hai ROM, có logo NXT Desk.
- Cải thiện lấy tên người gọi Messenger, cập nhật banner khi tên đến muộn.
- OTA trong Cài đặt, chọn đúng ROM, kiểm tra SHA-256, cài qua thư mục tạm và giữ bản trước.
- Thông tin phiên bản, tác giả và donate trên Brick/PC/Android.
- Tự ẩn tab khi để yên trong Desk/Nghe nhạc: Tắt, 5/10/15/30/60 giây; bấm để hiện lại điều khiển.
- Giữ thông báo, điều khiển nhạc/âm lượng, bìa nhạc/phổ, theo dõi PC, thời tiết, hình nền, slideshow, đồng hồ và Google Calendar.
- Google Tasks được gỡ khỏi bản public.

<a id="huong-dan"></a>
## Hướng dẫn cho người mới

Xem [hướng dẫn cài đặt và sử dụng đầy đủ](docs/HUONG_DAN_v2.0.md).

Giải nén gói đúng ROM vào gốc thẻ nhớ. NX Redux và NextUI mở **Tools → NXT Retro Desk**; Stock mở **Apps → Nxt_Retro_Desk**. Cài EXE/APK trên thiết bị muốn ghép, cùng mạng Wi-Fi/LAN; Brick **MENU → Kết nối thiết bị** để lấy IP và mã 6 số.

iPhone / iPad: tải **nRF Connect for Mobile** (Nordic, miễn phí) trên App Store để ghép lần đầu, xem mục 3 trong hướng dẫn. Khi chuyển sang app khác dùng Bluetooth của Brick với iPhone (ví dụ NXT Retro GamePad), vào Cài đặt › Bluetooth trên iPhone **Quên thiết bị** Brick trước rồi mới kết nối lại; quay về Desk thì quên lần nữa và ghép lại qua nRF Connect.

B → Chạy nền để tiếp tục nhận thông báo; mở app lại để quay về phiên cũ.

## Giới hạn đã biết

NextUI và Stock có banner trong các ứng dụng SDL/NXT tương thích; không bảo đảm hiện trong mọi game. FPS và nhiệt độ PC phụ thuộc cảm biến, quyền, API đồ họa và anti-cheat. Tên/nội dung thông báo phụ thuộc dữ liệu mà điện thoại cung cấp. Các kiểm tra tự động không thay thế thử trên Brick/Windows/Android thật.

## Tác giả và donate

Nguyễn Xuân Thông (Spring Thông). PayPal: **thongkhung2@gmail.com**. [QR ngân hàng / Donate](https://nxt-retro-website.vercel.app/#support).

Mã nguồn đầy đủ ở file **Source.zip** của từng bản phát hành. Giấy phép GPL-3.0-only; xem LICENSE và licenses/.
