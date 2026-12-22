# Bể Cá

App Flutter điều khiển bể cá Escreen ESP32 qua Bluetooth.

- **Cho ăn:** dốc điện thoại sang trái, phải hoặc úp đầu máy xuống, hạt rơi vào bể đúng phía đó.
- **Vẽ cá:** vẽ bằng ngón tay, xem cá bơi thử rồi thả vào bể. Vẽ đầu cá quay sang phải.
- **Trong bể:** xem cá lớn đến đâu, vớt ra, thả lại, đổi số cá `<o)))><`.

## Bản web

Thư mục `docs/` là bản web, làm được mọi việc như app mà không cần cài. Cần mở qua HTTPS, trên Chrome của Android.
iPhone: Safari chỉ đọc được cảm biến nghiêng, muốn kết nối bể thì mở bằng ứng dụng Bluefy.

## Lấy file APK mà không cần cài Flutter

1. Tạo repo mới trên GitHub và đẩy toàn bộ thư mục này lên nhánh `main`.
2. Mở tab **Actions**, chờ "Build APK" có dấu xanh.
3. Mở mục **Releases**, tải `be_ca.apk` về điện thoại rồi cài (cho phép cài từ nguồn không xác định).

APK này ký bằng khoá thử nghiệm: dùng cá nhân được, không đưa lên Google Play được.
Mỗi lần build có thể ra khoá khác, nên nếu báo xung đột khi cập nhật thì gỡ bản cũ trước.

## Cài đặt từ mã nguồn

Mạch phải chạy sketch trong `firmware/Escreen_Fish_App`. Máy tính cần Flutter SDK, Android Studio (Android) hoặc Xcode (iPhone).

```
cd be_ca
dart run tool/setup.dart
flutter run
```

Lệnh `setup.dart` chỉ cần chạy một lần: nó tạo thư mục Android/iOS/macOS và thêm quyền Bluetooth, cảm biến.
Với iPhone, mở `ios/Runner.xcworkspace` và chọn Team ở mục Signing trước khi chạy.

Phải thử trên điện thoại thật, vì máy ảo không có Bluetooth.

## Khi không kết nối được

- Kiểm tra bể đang cắm nguồn và app đã được cấp quyền Bluetooth. Android 11 trở xuống cần thêm quyền Vị trí và bật định vị.
- Bể chỉ nhận một điện thoại một lúc.

## Sửa giao thức

Mã lệnh nằm ở `lib/model/protocol.dart` và đầu file `Escreen_Fish_App.ino`. Sửa bên này thì phải sửa bên kia.
