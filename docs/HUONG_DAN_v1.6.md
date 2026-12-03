# NXT Retro Desk 1.6 Public — Cài đặt và sử dụng

Tác giả: **Nguyễn Xuân Thông (Spring Thông)**. Dành cho TrimUI Brick / Brick Pro, hai gói NX Redux và Stock; bộ nhận Windows x64 và Android 8 trở lên. Điện thoại và máy tính kết nối qua Wi-Fi. iPhone đang tạm ngưng trong bản này.

## 1. Chọn và cài đúng gói

| Máy game đang dùng ROM | File chỉ cài trên Brick | Gói trọn bộ có EXE và APK |
|---|---|---|
| NX Redux | `NXT_Retro_Desk_v1.6_NXRedux.zip` | `NXT_Retro_Desk_v1.6_Full_NXRedux.zip` |
| Stock gốc TrimUI | `NXT_Retro_Desk_v1.6_Stock.zip` | `NXT_Retro_Desk_v1.6_Full_Stock.zip` |

1. Trên Brick đang có Desk cũ: mở app, nhấn B → **Tắt hẳn**. Nếu không chắc app đã tắt, khởi động lại Brick trước khi chép.
2. Tắt máy, tháo thẻ nhớ và cắm vào PC. Giải nén **nội dung ZIP vào gốc thẻ**, chấp nhận gộp thư mục và chép đè khi được hỏi. Không xóa thư mục Desk hoặc dữ liệu cũ.
3. NX Redux phải có `Tools/NXT Retro Desk.pak/launch.sh`; Stock phải có `Apps/Nxt_Retro_Desk/launch.sh`. Tránh lồng thêm một thư mục mang tên file ZIP. Riêng Stock dùng đúng tên **Nxt_Retro_Desk**, không có khoảng trắng. Nếu đã chép gói Stock đầu tiên, tắt hẳn Desk rồi xóa thư mục app cũ `Apps/NXT Retro Desk` trước khi giải nén lại; dữ liệu ở `Desk/Userdata/stock` được giữ nguyên.
4. Cắm thẻ vào Brick, bật máy. NX Redux mở **Tools → NXT Retro Desk**; Stock mở **Apps → Nxt_Retro_Desk**. Nếu chưa thấy icon, khởi động lại hoặc làm mới danh sách app của ROM.
5. Gói Full còn có thư mục `PC`, `Android`, `Source` và hướng dẫn này. File EXE/APK cũng có thể tải riêng ở GitHub Releases.

Tải chính thức: https://github.com/SpringThong/NXT-Retro-Desk/releases/latest

## 2. Ghép đôi Android

1. Cài `NXT_Desk_Android_v1.6.apk` lên điện thoại. Nếu được hỏi, cho phép ứng dụng trình duyệt/quản lý file cài APK. APK này giữ cùng chứng chỉ với bộ 1.5 Test vừa phát hành nên có thể cài đè bộ đó.
2. Cho Brick và Android dùng **cùng một mạng Wi-Fi**. Tránh Wi-Fi khách có chặn các thiết bị nhìn thấy nhau.
3. Trên Brick nhấn **MENU → Ghép đôi điện thoại / PC**; ghi lại IP và mã 6 số.
4. Trên Android mở **NXT Desk**; bấm tên Brick tìm thấy hoặc nhập IP, nhập mã 6 số → **Ghép đôi**.
5. Cấp ba nhóm quyền trong app: **Đọc thông báo**; **Cuộc gọi/danh bạ/SMS/lịch/vị trí** theo tính năng muốn dùng; và **Không tối ưu pin**. Android mới có thể hỏi thêm quyền hiện thông báo của chính NXT Desk.
6. Với OnePlus/OxygenOS: cho phép NXT Desk hoạt động nền trong phần quản lý pin của điện thoại. Giữ thông báo dịch vụ kết nối của NXT Desk để Android không dừng app.

Thông báo chỉ chuyển được nội dung mà ứng dụng nguồn và Android cho phép đọc. Nếu điện thoại đang ẩn tên/nội dung vì quyền riêng tư, Brick cũng không thể tự lấy lại. Bản 1.6 ưu tiên tên từ Person/CallStyle và các trường chi tiết của thông báo Messenger, cập nhật lại banner khi tên đến muộn.

## 3. Ghép đôi Windows

1. Chạy `NXT_Desk_PC_v1.6.exe` trên Windows x64 bằng quyền quản trị, chấp nhận hộp thoại Windows nếu bạn tin file tải từ repo chính thức.
2. Cho PC và Brick dùng cùng LAN: PC có thể nối Ethernet, Brick dùng Wi-Fi từ cùng router.
3. Mở biểu tượng NXT Desk ở khay hệ thống → **Ghép đôi với Brick**. Chọn Brick hoặc nhập IP, nhập mã 6 số trên Brick → **Ghép đôi**.
4. Cho phép NXT Desk qua Windows Firewall ở mạng riêng nếu Windows hỏi. Dịch vụ dùng TCP 47800 và UDP 47801 để tìm máy; có thể nhập IP khi broadcast bị chặn.
5. Khay hệ thống có mục **CPU / FPS game và biểu đồ**. Có thể bật chạy cùng Windows và gửi thông báo PC sang Brick.

Không cần cài .NET riêng vì EXE đã kèm runtime. Cài CPU/FPS tùy chọn: chạy `PC/Cai_Bo_Doc_CPU_FPS.cmd` để mở các trang tải chính thức. MSI Afterburner / RTSS là phần mềm riêng; không kèm hay tự cài file MSI bên ngoài.

## 4. Các nút thường dùng trên Brick

| Nút | Chức năng |
|---|---|
| D-pad | Di chuyển, chọn hàng; xem gợi ý dưới màn hình |
| A | Chọn / xác nhận |
| B | Quay lại; từ Home mở lựa chọn chạy nền hoặc tắt hẳn |
| MENU | Bảng nhanh; có mục ghép đôi |
| X ở Home | Cài đặt |
| L1 / R1 | Chuyển tab trong một mục |
| HOME bên hông | Thuộc hệ thống của ROM; không được đổi thành nút B |

Trong **Thông báo**: ↑↓ chọn tin, A trả lời nhanh nếu app nguồn có nút trả lời, Y xóa một tin, X vào **Chọn nhiều**. Ở chế độ chọn nhiều: A chọn/bỏ từng tin, X chọn tất cả trong tab, Y xóa các mục đã chọn, B hủy. Xóa hàng loạt chỉ dọn lịch sử trên Brick.

## 5. Nhạc, thời tiết, hình nền và Desk

- **Desk → Nghe nhạc**: A phát/dừng, ←→ chuyển bài, ↑↓ âm lượng, X đổi nguồn Brick/PC/điện thoại. Trên Android hãy mở Spotify và phát một bài trước để có phiên media hoạt động.
- Muốn phổ âm thanh thật trên Android, bấm **Bật phổ thật từ âm thanh phát** trong APK và cấp quyền app yêu cầu. App dùng luồng âm thanh phát, không dùng tiếng thu từ micro để giả lập phổ.
- **Desk → Thời tiết**: dùng GPS từ Android khi đã cấp vị trí chính xác; tên khu vực dựa trên dịch vụ định vị. Không có GPS thì dữ liệu thành phố/IP chỉ là vị trí gần đúng. Ảnh nền chọn theo thời tiết và ngày/đêm khi có dữ liệu.
- **Cài đặt → Hình nền và nền mờ**: chọn ảnh sẵn, ảnh trong `Desk/Wallpapers` hoặc ảnh online theo chủ đề; có tùy chọn tự đổi theo thời gian/thời tiết.
- **Desk → Thư viện ảnh**: chọn chủ đề online, thời gian đổi ảnh. A vào trình chiếu toàn màn chỉ ảnh; B/A/START trở lại điều khiển.
- Desk còn có nhiều mặt đồng hồ, lịch âm và đồng hồ tập trung.
- **Cài đặt → Tự ẩn thanh tab khi không thao tác**: Tắt, 5, 10, 15, 30 hoặc 60 giây; mặc định 10 giây. Áp dụng cho các màn Desk, gồm Nghe nhạc. Hết thời gian, tab và gợi ý tự ẩn để xem bìa/phổ/đồng hồ gọn hơn. Lần bấm nút đầu hiện lại điều khiển; bấm lần tiếp theo để thao tác, tránh nhầm tạm dừng/chuyển bài. Cuộc gọi vẫn được ưu tiên.

## 6. Google Calendar — không cần Google Cloud

1. Trong cài đặt tài khoản Google trên Android, bật đồng bộ **Lịch / Calendar**.
2. Mở Google Calendar và đợi lịch xuất hiện trên điện thoại.
3. Trong NXT Desk Android bấm **Cấp quyền và đồng bộ Google Calendar**, chấp nhận quyền Lịch; bấm **Đồng bộ lịch ngay**.
4. Brick → **Desk → Đồng hồ → X** để xem lịch 30 ngày tới. ↑↓ chọn, A xem chi tiết, Y yêu cầu đồng bộ, B quay lại. Có bản lưu để đọc khi điện thoại ngắt kết nối.

Đây là chức năng xem lịch; chỉnh sửa lịch trong Google Calendar rồi đồng bộ lại.

## 7. Chạy nền và thông báo nổi

Từ Home nhấn **B → Chạy nền**. Sau đó có thể chơi game hoặc mở ứng dụng khác. Mở NXT Desk lại từ menu ROM để quay về phiên đang dùng. Muốn dừng hoàn toàn: B → **Tắt hẳn**.

Bật **Cài đặt → Thông báo nổi khi chạy nền**; bấm Y ở dòng này để thử banner. Chọn **Nội dung trên banner → Hiện đầy đủ** nếu muốn xem tên và nội dung. Không làm phiền, chế độ chỉ cuộc gọi và các tùy chọn riêng tư có thể làm một số banner không hiện.

NX Redux dùng OSD của hệ thống khi ROM có dịch vụ tương ứng. Stock hoặc ROM thiếu dịch vụ OSD dùng lớp phủ SDL trong các app NXT tương thích sau khi bật lại ứng dụng đó; không bảo đảm banner trong mọi game của Stock. LED/rung phụ thuộc phần cứng và firmware. Desk không giành framebuffer hoặc nút bấm của trò chơi.

## 8. Cập nhật OTA

1. Brick có Wi-Fi → **Cài đặt → Cập nhật OTA** → A kiểm tra.
2. Nếu có bản mới: A tải gói dành cho đúng ROM. Có thể trở lại sử dụng app trong khi tải.
3. Sau khi gói đã xác thực SHA-256: A → xác nhận **Cài và mở lại**. Giữ máy có nguồn ổn định trong lúc cài.
4. Desk thoát, giải nén sang thư mục tạm, kiểm tra gói rồi thay app và mở lại. Cấu hình/ghép đôi/lịch sử nằm ngoài thư mục app. Bản trước được giữ trong thư mục sao lưu ẩn cạnh thư mục app.
5. Gói lỗi, sai checksum, sai ROM, đường dẫn không an toàn hoặc thiếu thành phần sẽ bị từ chối. App hiện tại được giữ nguyên khi cài thất bại.

OTA này cập nhật **app Brick**, không cập nhật ROM. EXE/APK có nút mở GitHub Releases để tải/cài bản mới; cần nâng bộ nhận tương ứng nếu ghi chú phiên bản yêu cầu. Từ 1.5 Test lên 1.6 cần chép gói này một lần vì 1.5 chưa có bộ cài OTA.

## 9. Thông số PC và FPS

NXT Desk đọc dữ liệu hiện có từ Windows, LibreHardwareMonitor, MSI Afterburner/RTSS hoặc PresentMon. Để tăng khả năng có FPS: mở cửa sổ CPU/FPS trên PC, bật **Đọc FPS game**, rồi làm theo tab hướng dẫn của app. RTSS cần mở trước game; khả năng đọc phụ thuộc API đồ họa, anti-cheat và quyền hệ thống. Không bảo đảm mọi game cung cấp FPS. Khi không có mẫu, ứng dụng báo nguồn chưa có dữ liệu.

Xung CPU được lấy từ bộ đọc Windows/nguồn tương thích Task Manager khi có; cách lấy mẫu và khoảng cập nhật có thể khiến số nhìn lệch nhẹ. Nhiệt độ CPU cần cảm biến/driver thật mà phần cứng cho phép đọc; không có nguồn hợp lệ thì không nên coi số hiển thị là phép đo đã xác minh trên máy thật.

## 10. Thông tin, donate và báo lỗi

Brick: **Cài đặt → Thông tin / Tác giả / Donate**. Android có mục Thông tin/Donate ở cuối trang; PC có trong menu khay hệ thống.

- Tác giả: Nguyễn Xuân Thông (Spring Thông).
- PayPal: `thongkhung2@gmail.com`.
- QR ngân hàng: có trong màn Thông tin của Brick và trang https://nxt-retro-website.vercel.app/#support . Donate hoàn toàn tự nguyện.
- Báo lỗi: https://github.com/SpringThong/NXT-Retro-Desk/issues . Ghi ROM, máy, phiên bản, thao tác gây lỗi và gửi `NXT_Desk_Log.txt` trong thư mục app. Kiểm tra và che tên/nội dung riêng tư trong log trước khi đăng công khai.

Chữ ký APK được ghi trong `APK_CERTIFICATE.txt`. Mã nguồn và giấy phép thư viện được kèm để phát triển bản sau. Phiên bản public không có chức năng iPhone hoạt động; OTA dành chỗ cho các bản bổ sung sau khi được thử thành công.
