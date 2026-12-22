# App và web

Hai bản làm cùng việc và dùng cùng giao thức. Hiện chúng là hai bộ code riêng, nên **thêm tính năng thì phải làm ở cả hai nơi**.

| | App Flutter | Web |
|---|---|---|
| Android | Có | Có, bằng Chrome |
| iPhone | Có mã nguồn, chưa build | Safari không có Bluetooth cho web. Bluefy có thể dùng được, chưa thử |
| Tự kết nối khi mở | Có | Không, trình duyệt bắt buộc bấm nút |
| Phát hành bản mới | Phải cài lại APK | Đẩy lên `main` là xong |

## App Flutter

| File | Việc |
|---|---|
| `lib/main.dart` | Khung app, thanh kết nối, ba tab |
| `lib/ble/tank_link.dart` | Tìm, kết nối, gửi lệnh, tự nối lại |
| `lib/model/protocol.dart` | Mã lệnh và đọc trạng thái |
| `lib/model/fish_art.dart` | Cá vẽ: thu nhỏ, bớt điểm, mã hoá |
| `lib/model/fish_store.dart` | Lưu bản vẽ trên điện thoại |
| `lib/pages/feed_page.dart` | Hũ đồ ăn và vật lý khi nghiêng |
| `lib/pages/draw_page.dart` | Vẽ cá |
| `lib/pages/tank_page.dart` | Xem, vớt, thả lại cá |
| `lib/ui/` | Màu sắc và hình cá bơi |

Thư viện: `universal_ble`, `sensors_plus`, `shared_preferences`. Không chọn `flutter_blue_plus` vì giấy phép của nó yêu cầu trả phí khi dùng thương mại.

### Chạy từ mã nguồn

Cần Flutter SDK, cùng Android Studio (Android) hoặc Xcode (iPhone).

```
dart run tool/setup.dart
flutter run
```

`setup.dart` chạy một lần: tạo thư mục `android`, `ios`, `macos` rồi thêm quyền Bluetooth và cảm biến. Các thư mục này chưa có trong repo. Nếu sau này sửa tay trong đó (đổi icon chẳng hạn), hãy commit chúng và bỏ bước `setup.dart` khỏi `.github/workflows/apk.yml`.

Với iPhone, mở `ios/Runner.xcworkspace` và chọn Team ở mục Signing. Máy ảo không có Bluetooth, phải thử trên máy thật.

### APK

Mỗi lần đẩy thay đổi của app lên `main`, GitHub Actions tự chạy test, build APK và đăng vào **Releases**. Thay đổi chỉ nằm ở firmware, web hoặc tài liệu thì không build. Có thể chạy tay trong tab Actions.

APK đang ký bằng khoá thử nghiệm tạo mới ở mỗi lần build. Hệ quả: **bản mới không cài đè lên bản cũ được, phải gỡ bản cũ trước**, và gỡ app thì mất bản vẽ lưu trên máy. Muốn hết lỗi này thì tạo một khoá cố định, để trong GitHub Secrets và cấu hình ký trong thư mục `android`.

## Web

Không dùng framework, không cần build.

| File | Việc |
|---|---|
| `docs/index.html` | Giao diện và CSS |
| `docs/fish.js` | Cá vẽ và giao thức, dùng chung với bộ thử firmware |
| `docs/app.js` | Bluetooth, cảm biến, hũ đồ ăn, vẽ cá, thông tin máy |

GitHub Pages đăng thư mục `docs` của nhánh `main`. Cảm biến và Bluetooth chỉ hoạt động trên HTTPS hoặc `localhost`.

Thử trên máy tính:

```
python3 -m http.server -d docs 8000
```

Thử tự động với cảm biến và bể giả lập:

```
pip install playwright && playwright install chromium
python3 tool/test_web.py
```

## Nghiêng để cho ăn

Hạt lăn theo trọng lực thật. Hạt rơi ra khi trọng lực theo trục màn hình vượt ngưỡng:

- cạnh trái hoặc phải: trên 5 m/s², tức nghiêng khoảng 30°
- cạnh trên: dưới -1,5 m/s², tức đầu máy đã chúc xuống

App lấy trọng lực từ gia tốc kế, web tính từ góc `beta` và `gamma` vì dấu gia tốc giữa iPhone và Android khác nhau. Ngưỡng nằm ở `openTop`, `openLeft`, `openRight` trong `feed_page.dart` và hàm `open()` trong `app.js`.
