# NXT Retro Desk 1.6 Public

Ứng dụng kết nối Windows / Android với TrimUI Brick / Brick Pro. Có hai bộ cài **NX Redux** và **Stock**.

Tác giả: **Nguyễn Xuân Thông (Spring Thông)**.

## Tải ứng dụng

[Tải bản mới nhất trên GitHub Releases](https://github.com/SpringThong/NXT-Retro-Desk/releases/latest).

- **Full NXRedux**: app Brick dành cho NX Redux + EXE + APK + mã nguồn + hướng dẫn.
- **Full Stock**: app Brick dành cho Stock + EXE + APK + mã nguồn + hướng dẫn.
- Có các file cài Brick, Windows và Android riêng trong Assets.

**Bản sửa Stock:** thư mục đúng là `Apps/Nxt_Retro_Desk/`, không có khoảng trắng. Gói 1.6 đã được cập nhật lại.

## Điểm mới 1.6

- Public cho hai ROM, có logo NXT Desk.
- Cải thiện lấy tên người gọi Messenger, cập nhật banner khi tên đến muộn.
- OTA trong Cài đặt, chọn đúng ROM, kiểm tra SHA-256, cài qua thư mục tạm và giữ bản trước.
- Thông tin phiên bản, tác giả và donate trên Brick/PC/Android.
- Tự ẩn tab khi để yên trong Desk/Nghe nhạc: Tắt, 5/10/15/30/60 giây; bấm để hiện lại điều khiển.
- Giữ thông báo, điều khiển nhạc/âm lượng, bìa nhạc/phổ, theo dõi PC, thời tiết, hình nền, slideshow, đồng hồ và Google Calendar.
- Google Tasks được gỡ khỏi bản public. iPhone vẫn đang tạm ngưng.

<a id="huong-dan"></a>
## Hướng dẫn cho người mới

Xem [hướng dẫn cài đặt và sử dụng đầy đủ](docs/HUONG_DAN_v1.6.md).

Giải nén gói đúng ROM vào gốc thẻ nhớ. NX Redux mở **Tools → NXT Retro Desk**; Stock mở **Apps → Nxt_Retro_Desk**. Cài EXE/APK trên thiết bị muốn ghép. Cả hai cùng mạng LAN/Wi-Fi; Brick **MENU → Ghép đôi** để lấy IP và mã 6 số.

B → Chạy nền để tiếp tục nhận thông báo; mở app lại để quay về phiên cũ. Bản 1.5 Test cần chép 1.6 một lần; các lần nâng từ 1.6 dùng Cài đặt → Cập nhật OTA.

## Giới hạn đã biết

Stock có banner trong các ứng dụng SDL/NXT tương thích; không bảo đảm hiện trong mọi game. FPS và nhiệt độ PC phụ thuộc cảm biến, quyền, API đồ họa và anti-cheat. Tên/nội dung thông báo phụ thuộc dữ liệu mà điện thoại cung cấp. Các kiểm tra tự động không thay thế thử trên Brick/Windows/Android thật.

## Tác giả và donate

Nguyễn Xuân Thông (Spring Thông). PayPal: **thongkhung2@gmail.com**. [QR ngân hàng / Donate](https://nxt-retro-website.vercel.app/#support).

Mã nguồn đầy đủ ở file **Source.zip** của từng bản phát hành. Giấy phép GPL-3.0-only; xem LICENSE và licenses/.
