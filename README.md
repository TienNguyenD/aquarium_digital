# Bể cá trong khối kính

Bể cá kỹ thuật số chạy trên mạch **Escreen ESP32 1.47"**, nhìn qua khối kính tách tia nên cá trông như bơi lơ lửng. Điều khiển bằng điện thoại: nghiêng máy để đổ đồ ăn, vẽ cá bằng ngón tay rồi thả vào bể.

- **Bản web:** https://tiennguyend.github.io/aquarium_digital/ (mở bằng Chrome trên Android)
- **App Android:** [tải be_ca.apk](https://github.com/TienNguyenD/aquarium_digital/releases/latest/download/be_ca.apk)

## Dùng thử

1. Nạp `firmware/Escreen_Fish_App` vào mạch ([cách nạp](tai_lieu/firmware.md#nạp-vào-mạch)).
2. Đặt khối kính lên màn hình, cổng USB ở bên phải người nhìn.
3. Mở bản web hoặc app, bấm **Kết nối**. Trên web thì chọn **Be Ca Escreen**.

Mạch chỉ nhận một điện thoại một lúc, nên đóng app trước khi dùng web.

| Nút BOOT trên mạch | Tác dụng |
|---|---|
| Bấm 1 lần | Thả thức ăn |
| Bấm 2 lần | Đổi số cá `<o)))><` |
| Giữ 1 giây | Đổi hướng nhìn |

## Trong repo có gì

| Thư mục | Nội dung |
|---|---|
| `firmware/Escreen_Fish_App` | **Firmware chính**, có Bluetooth, dùng với app và web |
| `firmware/Escreen_Glyph_Fish` | Bản cá ký tự, không có Bluetooth |
| `firmware/Escreen_Aquarium` | Bể cá màu chi tiết, không có Bluetooth |
| `firmware/simulator` | Chạy firmware trên máy tính để thử, không cần mạch |
| `lib`, `test`, `pubspec.yaml` | App Flutter |
| `docs` | Bản web. GitHub Pages đăng đúng thư mục này, nên đừng để tài liệu ở đây |
| `tool` | `setup.dart` tạo thư mục Android/iOS/macOS, `test_web.py` thử bản web |
| `tai_lieu` | Tài liệu để phát triển tiếp |

## Tài liệu

1. [Phần cứng](tai_lieu/phan_cung.md): chân kết nối, khối kính, hướng hiển thị
2. [Firmware](tai_lieu/firmware.md): cách nạp, cấu trúc code, các giới hạn
3. [Giao thức Bluetooth](tai_lieu/giao_thuc_bluetooth.md): từng byte giữa điện thoại và mạch
4. [App và web](tai_lieu/app_va_web.md): cấu trúc, cách build, cách phát hành
5. [Nhật ký và hướng phát triển](tai_lieu/nhat_ky_va_huong_phat_trien.md): đã làm gì, vì sao, còn gì chưa xong
