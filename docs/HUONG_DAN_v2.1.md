# NXT Retro Desk 2.1 — Cài đặt và sử dụng

Tác giả: **Nguyễn Xuân Thông (Spring Thông)**. Dành cho TrimUI Brick / Brick Pro với ba ROM: **NX Redux, NextUI và Stock**. Bộ nhận cho Windows x64 và Android 8 trở lên. Android và máy tính kết nối qua Wi-Fi; iPhone/iPad kết nối qua Bluetooth LE (mục 3).

## 1. Chọn và cài đúng gói

| ROM trên máy game | Chỉ app Brick | Gói trọn bộ (thêm EXE, APK) | Thư mục sau khi giải nén |
|---|---|---|---|
| NX Redux | `NXT_Retro_Desk_v2.1_NXRedux.zip` | `NXT_Retro_Desk_v2.1_Full_NXRedux.zip` | `Tools/NXT Retro Desk.pak/` |
| NextUI | `NXT_Retro_Desk_v2.1_NextUI.zip` | `NXT_Retro_Desk_v2.1_Full_NextUI.zip` | `Tools/tg5040/NXT Retro Desk.pak/` |
| Stock gốc TrimUI | `NXT_Retro_Desk_v2.1_Stock.zip` | `NXT_Retro_Desk_v2.1_Full_Stock.zip` | `Apps/Nxt_Retro_Desk/` |

1. Nếu Brick đang có Desk cũ: mở app, nhấn B → **Tắt hẳn**. Không chắc app đã tắt thì khởi động lại Brick trước khi chép.
2. Tắt máy, cắm thẻ nhớ vào PC. Giải nén **nội dung ZIP vào gốc thẻ**, đồng ý gộp thư mục và chép đè. Không xóa thư mục Desk hay dữ liệu cũ.
3. Kiểm tra có `launch.sh` trong đúng thư mục ở bảng trên, không lồng thêm thư mục mang tên file ZIP. Stock dùng đúng tên **Nxt_Retro_Desk** (gạch dưới, không khoảng trắng).
4. Cắm thẻ vào Brick và bật máy. NX Redux và NextUI mở **Tools → NXT Retro Desk**; Stock mở **Apps → Nxt_Retro_Desk**.
5. Gói Full có thêm thư mục `PC`, `Android`, `Source` và hướng dẫn này. EXE/APK cũng tải riêng được ở GitHub Releases.

Đang dùng 1.6, 1.9, 2.0 hoặc bản thử 2.1 thì cập nhật bằng **Cài đặt → Cập nhật OTA** (mục 11). NextUI có OTA từ 2.0.

Tải chính thức: https://github.com/SpringThong/NXT-Retro-Desk/releases/latest

## 2. Ghép đôi Android

1. Cài `NXT_Desk_Android_v2.1.apk`. Nếu được hỏi, cho phép trình duyệt hoặc trình quản lý file cài APK.
   - Đang có NXT Desk 2.0 hoặc bản thử 2.1: cài đè, không cần ghép lại.
   - Đang có NXT Desk 1.6 hoặc cũ hơn: gỡ app đó trước (khóa ký khác), cài 2.1 rồi ghép đôi lại.
2. Cho Brick và Android dùng **cùng một mạng Wi-Fi**. Tránh Wi-Fi khách có chặn các máy nhìn thấy nhau.
3. Trên Brick nhấn **MENU → Kết nối thiết bị → Android**, ghi lại IP và mã 6 số.
4. Trên Android mở **NXT Desk**, chọn tên Brick tìm thấy hoặc nhập IP, nhập mã 6 số → **Ghép đôi**.
5. Cấp quyền trong app: **Đọc thông báo**; **Cuộc gọi/danh bạ/SMS/lịch/vị trí** theo tính năng muốn dùng; **Không tối ưu pin**. Android mới có thể hỏi thêm quyền hiện thông báo của chính NXT Desk.
6. Với OnePlus/OxygenOS: cho phép NXT Desk hoạt động nền trong phần quản lý pin, giữ thông báo dịch vụ kết nối của NXT Desk.

APK 2.1 gửi thêm báo thức kế tiếp, trạng thái đang sạc, số cuộc gọi nhỡ chưa xem (cần quyền Nhật ký cuộc gọi) và giờ của điện thoại để Brick tự chỉnh giờ.

Thông báo chỉ chuyển được nội dung mà app nguồn và Android cho phép đọc. Nếu điện thoại ẩn tên/nội dung vì quyền riêng tư, Brick cũng không lấy lại được.

## 3. Ghép iPhone / iPad (Bluetooth LE)

iPhone gửi thông báo, cuộc gọi, pin và điều khiển nhạc cho Brick qua **Bluetooth LE** (dịch vụ ANCS/AMS có sẵn trong iOS). Sau khi ghép không cần mở app nào trên iPhone. iPad làm giống hệt.

### Cần tải gì trên iPhone

- **nRF Connect for Mobile** của Nordic Semiconductor, miễn phí trên App Store (cần iOS 16 trở lên): https://apps.apple.com/app/id1054362403
- Chỉ dùng app này để **ghép lần đầu** (hoặc khi ghép lại). Không cần app NXT nào trên iPhone.

Vì sao cần nRF Connect: iOS không liệt kê phụ kiện chỉ có Bluetooth LE trong **Cài đặt › Bluetooth**, nên không thấy "NXT Desk" ở đó. Nếu ghép qua tên Brick hiện trong Cài đặt (Bluetooth thường), iOS chỉ gửi danh sách thông báo cũ, không gửi tin mới và không cho điều khiển nhạc.

### Các bước ghép

1. Cài nRF Connect. Nếu trước đây iPhone đã ghép với Brick: iPhone › Cài đặt › Bluetooth › bấm (i) cạnh mọi tên Brick / TrimUI / NXT › **Quên thiết bị này**.
2. Brick: **MENU → Kết nối thiết bị → iPhone / iPad → A Ghép iPhone**. Trong tối đa 3 phút Brick tạm tắt Bluetooth thường (tay cầm, tai nghe Bluetooth ngắt tạm).
3. iPhone: mở nRF Connect › **SCAN** › chọn **NXT Desk** › **CONNECT**.
4. Hai máy hiện cùng một mã: bấm A trên Brick, **Ghép đôi** trên iPhone. iPhone hỏi chia sẻ thông báo thì chọn **Cho phép**.
5. Ghép xong Brick tự bật lại Bluetooth thường. Thoát nRF Connect được. Từ đó iPhone tự nối lại qua BLE khi ở gần và đã mở khóa.

Trong **Kết nối thiết bị → iPhone / iPad**: A ghép lại, Y tắt/bật nhận iPhone, X quên iPhone. Thanh trạng thái luôn có chữ **iOS** kèm pin iPhone: chấm màu là đang kết nối, chấm tối là chưa kết nối, chấm vàng là iPhone đang nối qua Bluetooth thường và cần ghép lại theo các bước trên.

### Lưu ý khi chuyển sang app Bluetooth khác

iPhone chỉ giữ **một** ghép đôi cho mỗi máy Brick. Desk và các app khác dùng Bluetooth của Brick với iPhone (ví dụ **NXT Retro GamePad** dùng Brick làm tay cầm cho iPhone) sẽ giành nhau chỗ ghép đó.

- **Từ Desk sang app khác** (ví dụ GamePad): iPhone › Cài đặt › Bluetooth › (i) cạnh **NXT Desk** / tên Brick › **Quên thiết bị này**, rồi mới kết nối lại theo hướng dẫn của app kia.
- **Quay lại Desk**: quên thiết bị Brick trên iPhone một lần nữa, rồi ghép lại qua nRF Connect như các bước ở trên.

Không quên thiết bị trước khi chuyển thì iPhone thường báo kết nối không thành công hoặc Desk mất thông báo.

### Từ chối cuộc gọi và tin nhắn iPhone

- Cuộc gọi đến: bấm **B Từ chối** trên màn hình cuộc gọi của Desk, hoặc giữ SELECT khi đang chơi game (mục 9). Nút chỉ hiện khi iOS cho phép phụ kiện từ chối. Nếu Desk báo "iPhone chưa nhận lệnh từ chối", quên thiết bị Brick trên iPhone rồi ghép lại để iOS cấp lại quyền.
- Tin nhắn iPhone chỉ hiển thị, không trả lời được từ Brick.
- App iPhone chưa có logo sẵn trong Desk được lấy icon từ App Store khi Brick có Wi-Fi, sau đó lưu lại để dùng không cần mạng.

## 4. Ghép đôi Windows

1. Chạy `NXT_Desk_PC_v2.1.exe` trên Windows x64, chấp nhận hộp thoại Windows nếu bạn tin file tải từ repo chính thức. EXE 2.0 vẫn dùng được với Brick 2.1.
2. Cho PC và Brick dùng cùng mạng LAN: PC có thể nối dây, Brick dùng Wi-Fi của cùng router.
3. Brick: **MENU → Kết nối thiết bị → PC** để xem mã. Trên PC mở biểu tượng NXT Desk ở khay hệ thống → **Ghép đôi với Brick**, chọn Brick hoặc nhập IP, nhập mã 6 số.
4. Cho phép NXT Desk qua Windows Firewall ở mạng riêng nếu được hỏi. Desk dùng TCP 47800 và UDP 47801.
5. Khay hệ thống có mục **CPU / FPS game và biểu đồ**, chạy cùng Windows và gửi thông báo PC sang Brick.

EXE đã kèm runtime .NET. Muốn đọc CPU/FPS đầy đủ hơn: chạy `PC/Cai_Bo_Doc_CPU_FPS.cmd` để mở các trang tải chính thức (MSI Afterburner/RTSS không được kèm sẵn).

Mục **PC** trên Brick: Tổng quan có FPS lớn (kèm 1% low, trung bình, mục tiêu, thời gian chơi), biểu đồ và đồng hồ nhiệt độ CPU/GPU. Để yên một lúc thì mục PC tự toàn màn hình (thời gian chờ theo **Cài đặt → Tự ẩn thanh tab**); bấm nút bất kỳ để hiện lại thanh trên. Khi PC đang kết nối, mục PC không tự tối màn hình.

## 5. Các nút thường dùng trên Brick

| Nút | Chức năng |
|---|---|
| D-pad | Di chuyển, chọn hàng; xem gợi ý dưới màn hình |
| A | Chọn / xác nhận |
| B | Quay lại; ở Home mở lựa chọn chạy nền hoặc tắt hẳn |
| MENU | Bảng nhanh, có **Kết nối thiết bị** (Android · iPhone / iPad · PC) |
| X ở Home | Cài đặt |
| L1 / R1 | Chuyển tab |
| HOME bên hông | Thuộc ROM, Desk không dùng |

Trong **Thông báo**: ↑↓ chọn tin, A trả lời nhanh nếu app nguồn hỗ trợ, Y xóa một tin, X vào **Chọn nhiều** (A chọn từng tin, X chọn tất cả trong tab, Y xóa các mục đã chọn, B hủy). Xóa chỉ dọn lịch sử trên Brick.

Thông báo hiện được chữ Trung, Nhật, Hàn, Thái và emoji. Emoji là icon nét đơn sắc theo màu chữ; emoji ghép (như gia đình) hiện thành từng hình riêng.

## 6. Bàn phím trên màn hình

Dùng cho Ghi chú và Tin nhắn nhanh.

| Nút | Chức năng |
|---|---|
| D-pad, A | Chọn phím, gõ |
| B | Xóa lùi |
| Y | Dấu cách |
| X | Chữ hoa |
| L1 / R1 | Di chuyển con trỏ |
| SELECT | Bật/tắt gõ Telex |
| START | Xong |
| MENU | Bỏ thay đổi |

Telex: aa → â, aw → ă, ee → ê, oo → ô, ow → ơ, uw → ư, dd → đ; s f r x j thêm dấu sắc, huyền, hỏi, ngã, nặng; z xóa dấu.

## 7. Nghe nhạc

**Desk → Nghe nhạc**: X đổi nguồn **Brick / PC / Android / iPhone**, A phát/dừng, bấm ←→ chuyển bài, **giữ ←→ để tua** (10 giây mỗi bước), ↑↓ âm lượng.

- **Brick trên NX Redux**: điều khiển đầy đủ NXT Retro Music hoặc Music của NX Redux, có bìa và phổ thật.
- **Brick trên Stock / NextUI**: Desk hiện bài NXT Retro Music đang phát (tên bài, ca sĩ, bìa trong file hoặc ảnh `cover.jpg` cạnh bài, thời gian). ↑↓ chỉnh âm lượng của máy. Phát/dừng, chuyển bài và tua cần bản NXT Retro Music có cổng điều khiển cho Desk; Desk đã sẵn sàng và tự dùng khi Music có cổng này. Trước đó phổ chỉ là phổ minh họa.
- **PC / Android**: tua cần app NXT Desk 1.9 trở lên và trình phát cho phép tua. Trên Android hãy mở trình phát và phát một bài trước để có phiên media.
- **iPhone**: tua theo bước do app nhạc trên iPhone quy định (thường 15 giây), chỉ có ở app hỗ trợ. Bìa được tìm theo tên bài và ca sĩ trên iTunes (cần Wi-Fi; Brick gửi tên bài/ca sĩ tới Apple để tìm). Nhạc phát trên iPhone, không đi qua Brick, nên phổ là phổ minh họa.
- Muốn phổ thật từ Android: bấm **Bật phổ thật từ âm thanh phát** trong APK và cấp quyền app yêu cầu.

## 8. Desk: đồng hồ, ghi chú, tập trung, thời tiết, hình nền

### Đồng hồ

**Desk → Đồng hồ**, ←→ đổi mặt. Có các mặt cũ và 5 mặt mới:

- **Nixie**: ống đèn neon, số cũ mờ dần khi đổi số.
- **LCD**: kiểu đồng hồ Casio có mặt kính.
- **Đồng hồ chữ**: giờ viết bằng chữ, mỗi phút lẻ sáng thêm một đèn ở góc.
- **Bảng thông tin**: giờ, thời tiết, pin, báo thức, cuộc gọi nhỡ, tin chưa đọc, nhạc đang phát và việc kế tiếp. Nội dung tự đổi theo máy đang kết nối (Android, iPhone, cả hai hoặc chưa có).
- **Giờ thế giới**: giờ tại chỗ bạn và 3 thành phố. ↑↓ chọn ô, **Y** mở danh sách 33 thành phố (↑↓ chọn, L1/R1 lật trang, A đặt vào ô). Giờ mùa hè của châu Âu, Mỹ/Canada, Úc và New Zealand được tự tính.

Giây chạy đều từng giây trên mọi mặt. Mặt kiểu đồ vật (Kim cổ điển, Lật số, LED, Nixie, LCD, Đồng hồ chữ, Giờ thế giới) có nền riêng; các mặt khác dùng hình nền của bạn. Ở tab Đồng hồ, **X** mở Google Calendar 30 ngày tới.

### Ghi chú và nhắc việc

**Desk → Ghi chú** (sau tab Tập trung): **X** tạo ghi chú mới, **A** mở ghi chú đang chọn để sửa, **Y** đánh dấu xong hoặc mở lại. Chữ gõ bằng bàn phím ở mục 6.

- Mỗi ghi chú có: công việc, ngày, giờ, nhắc trước (đúng giờ, 5, 15, 30 hoặc 60 phút), lặp lại (hằng ngày hoặc hằng tuần), vị trí (gõ tay, hoặc X để lấy vị trí hiện tại) và ghi chú thêm.
- Tới giờ nhắc: máy rung, đèn nháy cam và hiện bảng nhắc. A là **Xong**, B là **Báo lại 5 phút**. Đang chơi game thì banner có dòng "Giữ SELECT: xong · báo lại 5 phút".
- Desk không phát âm thanh khi nhắc.
- Việc kế tiếp hiện trên các mặt Lịch hẹn, Hình nền, Lịch âm và Bảng thông tin.
- Giờ của Brick tự chỉnh theo giờ mạng (khi có Wi-Fi) và giờ điện thoại Android. Tắt ở **Cài đặt → Đồng bộ giờ qua mạng**.

### Tập trung

**Desk → Tập trung**, ←→ đổi chế độ: Pomodoro, Làm sâu, Siêu tập trung, **Đếm ngược** (↑↓ chỉnh số phút, X chọn nhanh) và **Bấm giờ** (X ghi vòng). Đếm ngược và bấm giờ vẫn chạy khi Desk chạy nền.

### Thời tiết và hình nền

- **Desk → Thời tiết**: dùng GPS của Android khi đã cấp vị trí chính xác; không có GPS thì vị trí theo thành phố/IP chỉ gần đúng. Khi có Wi-Fi, nền là ảnh thật hợp với trời của từng nơi.
- **Cài đặt → Hình nền và nền mờ**: ảnh có sẵn, ảnh trong `Desk/Wallpapers` hoặc ảnh online theo chủ đề.
- **Cài đặt → Hình nền → Tự đổi hình nền**: *Theo thời tiết* hoặc *Sáng / chiều / đêm*. Desk dùng ảnh thật từ Wallhaven (đã lọc an toàn), tối đa 30 ảnh cho mỗi loại, làm mới mỗi tuần, tổng dung lượng giới hạn khoảng 160 MB. Bấm A ở hàng này để chọn nhịp đổi: 15, 30, 60 phút hoặc chỉ khi trời/buổi thay đổi. Không có mạng thì dùng cảnh có sẵn.
- **Desk → Thư viện ảnh**: chọn chủ đề và thời gian đổi ảnh; A trình chiếu toàn màn hình.
- **Cài đặt → Tự ẩn thanh tab**: Tắt, 5, 10, 15, 30 hoặc 60 giây. Lần bấm đầu chỉ hiện lại điều khiển.
- **Google Calendar** (không cần Google Cloud): bật đồng bộ Lịch trong tài khoản Google trên Android, trong APK bấm **Cấp quyền và đồng bộ Google Calendar** → **Đồng bộ lịch ngay**.

## 9. Chạy nền, thông báo nổi và giữ SELECT

Ở Home nhấn **B → Chạy nền** rồi chơi game hoặc mở app khác. Mở NXT Desk lại từ menu ROM để quay về phiên đang dùng; **B → Tắt hẳn** để dừng hoàn toàn.

Bật **Cài đặt → Thông báo nổi khi chạy nền**, bấm Y ở dòng này để thử banner. NX Redux dùng OSD của ROM. NextUI và Stock dùng lớp phủ trong các app NXT tương thích sau khi mở lại app đó; không bảo đảm banner trong mọi game.

Khi banner có dòng **Giữ SELECT**, giữ SELECT khoảng nửa giây để mở bảng chọn: ↑↓ chọn, A thực hiện, B đóng. Bảng tự đóng sau vài giây không bấm.

- **Cuộc gọi Android**: chọn một câu để từ chối kèm SMS gửi người gọi, hoặc *Chỉ từ chối, không nhắn*, hoặc *Tắt chuông điện thoại*. Cuộc gọi qua app (Zalo, Messenger…) chỉ có từ chối.
- **Tin nhắn Android**: chọn câu trả lời nhanh để gửi.
- **Cuộc gọi iPhone**: từ chối khi iOS cho phép.
- **Nhắc việc**: Xong hoặc Báo lại 5 phút.

Lần nhấn SELECT ngắn vẫn đi vào game như bình thường; Desk chỉ giữ phím khi bạn giữ SELECT đủ lâu, và trả phím lại cho game khi bảng đóng.

## 10. Tin nhắn nhanh

**Cài đặt → Tin nhắn nhanh**: thêm, sửa, xóa tối đa 12 câu của riêng bạn bằng bàn phím ở mục 6. Câu của bạn đứng đầu danh sách ở mọi chỗ có trả lời nhanh: trả lời thông báo trong Desk, bảng giữ SELECT, và từ chối cuộc gọi kèm SMS.

Màn hình cuộc gọi Android trong Desk có nút **X · Từ chối + nhắn** mở cùng danh sách: câu của bạn, rồi các câu có sẵn (đang bận, đang chơi game, đang lái xe, đang họp, sẽ gọi lại sau 30 phút).

## 11. Cập nhật OTA

1. Brick có Wi-Fi → **Cài đặt → Cập nhật OTA** → A kiểm tra.
2. Có bản mới: A tải gói đúng ROM đang dùng (NX Redux, NextUI hoặc Stock).
3. Gói đã xác thực SHA-256: A → **Cài và mở lại**. Giữ máy có nguồn ổn định.
4. Desk thoát, kiểm tra gói rồi thay app và mở lại. Cấu hình, ghép đôi, ghi chú, lịch sử nằm ngoài thư mục app; bản trước được giữ ở thư mục sao lưu ẩn cạnh app.

OTA cập nhật **app Brick**, không cập nhật ROM. EXE/APK mới tải ở GitHub Releases.

## 12. Thông tin, donate và báo lỗi

Brick: **Cài đặt → Thông tin / Tác giả / Donate**. Android có mục Thông tin ở cuối trang; PC có trong menu khay hệ thống.

- Tác giả: Nguyễn Xuân Thông (Spring Thông).
- PayPal: `thongkhung2@gmail.com`.
- QR ngân hàng: trong màn Thông tin của Brick và https://nxt-retro-website.vercel.app/#support . Donate hoàn toàn tự nguyện.
- Báo lỗi: https://github.com/SpringThong/NXT-Retro-Desk/issues . Ghi ROM, máy, phiên bản, thao tác gây lỗi, gửi `NXT_Desk_Log.txt` trong thư mục app. Lỗi iPhone gửi thêm `logs/iphone.txt` trong thư mục dữ liệu Desk. Che tên/nội dung riêng tư trước khi đăng công khai.

Chữ ký APK ghi trong `APK_CERTIFICATE.txt`. Mã nguồn và giấy phép thư viện có trong gói Source.
