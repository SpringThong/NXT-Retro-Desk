# Phát hành bản OTA tiếp theo

Nơi phát hành: `SpringThong/NXT-Retro-Desk`. App Brick chỉ kiểm tra khi người dùng bấm A/Y trong Cài đặt → Cập nhật OTA.

1. Tăng `DESK_VERSION`, `DESK_BUILD`, version/build trong công cụ đóng gói (`tools/package-public.py`, `tools/make-full.py`, `tools/make-manifest.py`), Android versionCode/versionName, Windows assembly version và `helperBuild` của bộ iPhone (`brick/ancs/main.go`). `build` phải là số nguyên tăng dần; 1.6 dùng 16001, 1.9 dùng 19000.
2. Build và thử hai gói `Tools/NXT Retro Desk.pak/` (NX Redux), `Apps/Nxt_Retro_Desk/` (Stock). Không đóng userdata/cache/khóa ký riêng vào ZIP.
3. Giữ cùng khóa ký APK để cài đè. Cấu hình khóa ký riêng qua biến môi trường, không commit khóa/mật khẩu. Người giữ dự án cần lưu khóa ký an toàn trước khi tự build các APK sau.
4. Tạo GitHub Release tag `v1.9`, tải các gói lên trước, xác minh SHA-256 và dung lượng. Sau khi assets hoàn chỉnh mới chạy `python3 tools/make-manifest.py dist` với **đúng các ZIP đã tải lên** và commit `ota/manifest.json` vào nhánh main. Build lại ZIP sẽ đổi SHA-256: luôn tạo manifest từ file đã đăng.
5. Mẫu manifest:

```json
{"schema":1,"version":"1.9","build":19000,"packages":{"nxredux":{"url":"https://github.com/SpringThong/NXT-Retro-Desk/releases/download/v1.9/NXT_Retro_Desk_v1.9_NXRedux.zip","sha256":"SHA256_HEX_64_CHARS","size":123456},"stock":{"url":"https://github.com/SpringThong/NXT-Retro-Desk/releases/download/v1.9/NXT_Retro_Desk_v1.9_Stock.zip","sha256":"SHA256_HEX_64_CHARS","size":123456}}}
```

Các URL phải thuộc GitHub Releases của repo này, HTTPS. Gói tối đa 64 MiB; trình cài kiểm tra ZIP/CRC, chặn đường dẫn ra ngoài, symlink, file trùng và sai ROM. Chỉ đổi thư mục app sau khi giải nén/kiểm tra thành công. Bản trước nằm ở `.nxt-desk-backup-nxredux` hoặc `.nxt-desk-backup-stock` cạnh app.

Nếu thêm giao thức/tính năng, giữ tương thích các bộ nhận cũ hoặc ghi rõ phiên bản EXE/APK tối thiểu trong release notes. 1.9: lệnh tua (`op:"seek"`) chỉ được gửi khi EXE/APK báo `seek:true` trong gói media, nên EXE/APK 1.6 vẫn chạy (chỉ không tua). Bộ cài OTA của 1.6 cấp quyền chạy cho launcher và `nxt-retro-desk`; `bin/tg5040/nxt-desk-ancs` (iPhone) được `session-launch.sh` và app tự `chmod 755` khi chạy. OTA 1.6 chỉ cài app Brick; EXE/APK mở trang Releases để người dùng cài phiên bản mới theo hệ điều hành.

Nếu cập nhật rồi app không mở, tắt máy, tháo thẻ và đổi tên thư mục app lỗi; sao chép thư mục backup về đúng tên ban đầu. Dữ liệu ở thư mục userdata được giữ riêng. Không xóa dữ liệu cá nhân khi sửa OTA.
