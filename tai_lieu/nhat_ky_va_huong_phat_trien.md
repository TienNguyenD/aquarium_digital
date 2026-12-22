# Nhật ký và hướng phát triển

Cập nhật: 22/12/2026.

## Đã làm

1. **Nhận diện mạch.** CH340, chip ESP32-D0WD-V3. Sketch nháy LED không sáng vì GPIO2 là chân màn hình.
2. **Thử màn hình** với đúng bảng chân của shop.
3. **Bể cá màu** (`Escreen_Aquarium`). Bản đầu vẽ dọc, nhìn qua khối kính bị sai hướng. Đã đổi sang cảnh ngang, lật gương.
4. **Cá ký tự** (`Escreen_Glyph_Fish`). Đổi sang nét đơn giản trên nền đen: hợp khối kính hơn và nhẹ hơn.
5. **Firmware có Bluetooth** (`Escreen_Fish_App`), nhận thức ăn và cá vẽ tay.
6. **App Flutter** và build APK tự động.
7. **Bản web**, đăng trên GitHub Pages.

## Quyết định và lý do

| Quyết định | Lý do |
|---|---|
| Tự vẽ thay vì dùng repo có sẵn | Aquarium_Espresso cần ESP32-S3 có PSRAM. ASCII Aquarium và esp32-cyd-aquarium làm cho màn cảm ứng 2.8". ASCII Aquarium không kèm giấy phép |
| Bluetooth thay vì WiFi | Không phải nhập mật khẩu, điện thoại vẫn giữ mạng, web cũng dùng được |
| Gửi cá dưới dạng nét vẽ, không gửi ảnh | Nhỏ hơn 500 byte, phóng to không vỡ, thân cá uốn được khi bơi |
| Web viết thuần, không dùng Flutter web | Nhẹ, tải nhanh, không cần build |

## Lỗi đã gặp

| Hiện tượng | Nguyên nhân | Cách sửa |
|---|---|---|
| Mạch khởi động lại liên tục khi thêm Bluetooth | Hết RAM: bộ đệm cả màn hình 110KB, Bluetooth không còn chỗ | Vẽ từng dải với một bộ đệm 14KB |
| Lỗi biên dịch `sync() was declared extern` | Trùng tên với hàm hệ thống | Đổi thành `syncApp()` |
| Hình trong khối kính nằm ngang | Khối kính lật và xoay hình | `rotation` 7 |

**Lưu ý khi thêm hàm nhận `Fish` hoặc `Art`:** Arduino IDE tự chèn khai báo hàm lên đầu file, trước cả cấu trúc, nên dễ báo `does not name a type`. Các dòng khai báo trước như `struct Fish;` ở đầu sketch là để tránh lỗi này, đừng xoá.

## Chưa kiểm chứng

Các phần này mới thử bằng giả lập, chưa có xác nhận trên thiết bị thật:

- [ ] App và web kết nối với mạch thật
- [ ] Hạt rơi đúng bên khi nhìn qua khối kính
- [ ] Tốc độ khung hình khi có nhiều cá vẽ và nhiều hạt
- [ ] iPhone (app và Bluefy)

## Nên làm tiếp

**Sửa trước**
- Khoá ký APK cố định, để cập nhật app không phải gỡ bản cũ.
- Đo tốc độ khi bể có đủ 6 con cá vẽ.

**Tính năng**
- **Gõ vào khối kính để thả thức ăn:** gắn MPU6050 vào D21 (SDA) và D22 (SCL). Kính cách điện và dày nên cảm ứng chạm trực tiếp không dùng được. Cách rẻ hơn là dán miếng đồng nối vào chân cảm ứng D33.
- Cá có mức đói và tâm trạng, thay cho việc chỉ lớn lên.
- Đồng hồ hoặc thời tiết trong bể. Cần WiFi, nên phải giải phóng bộ nhớ chương trình trước.
- Đổi hướng nhìn và màu cá ký tự từ điện thoại. Hiện chỉ đổi được hướng bằng nút BOOT.
- Chia sẻ cá vẽ giữa các điện thoại.
- Vỏ in 3D giữ khối kính đúng chỗ.

**An toàn:** Bluetooth đang không cần ghép đôi, ai ở gần cũng thả cá hoặc vớt cá được. Mang bể ra nơi công cộng thì nên thêm mã ghép đôi.
