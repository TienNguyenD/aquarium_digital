# Firmware

## Nạp vào mạch

Phiên bản đã dùng: Arduino IDE 2.3.4, gói board **esp32 3.3.1** (Espressif), thư viện **GFX Library for Arduino 1.5.9**.

1. Mở `firmware/Escreen_Fish_App/Escreen_Fish_App.ino`.
2. Chọn board **ESP32 Dev Module** và cổng COM của mạch.
3. Đóng Serial Monitor ở các cửa sổ Arduino khác, vì nó giữ cổng COM.
4. Bấm Upload. Lần đầu có thể mất vài phút.

Mở Serial Monitor ở **115200 baud** để kiểm tra. Chạy tốt thì 5 giây có một dòng:

```
23.2 fps, RAM trong 106712, app chua ket noi
```

Thấy `rst:0xc (SW_CPU_RESET)` lặp lại liên tục nghĩa là mạch đang lỗi và tự khởi động lại.

## Ba sketch

| Sketch | Mô tả | Tốc độ đo trên mạch |
|---|---|---|
| `Escreen_Fish_App` | Cá nét đơn giản, Bluetooth, cá vẽ tay | 22–25 khung/giây, chưa kết nối app |
| `Escreen_Glyph_Fish` | Cá nét đơn giản, không Bluetooth | Chưa đo |
| `Escreen_Aquarium` | Bể cá màu: 6 loài, rong, san hô, tia nắng | 10 khung/giây |

Mỗi sketch là một file độc lập, sửa bản này không ảnh hưởng bản kia.

## Escreen_Fish_App hoạt động thế nào

Mỗi vòng `loop()`:

1. `handleButton()` đọc nút BOOT.
2. `syncApp()` lấy lệnh Bluetooth trong hàng đợi, báo trạng thái cho app, lưu vào flash.
3. `step(dt)` tính chuyển động của cá, thức ăn, bong bóng.
4. `renderBand(i)` vẽ từng dải rồi gửi ra màn hình.

Những điểm cần biết trước khi sửa:

- **Vẽ theo dải.** Màn hình chia 8 dải cao 22 điểm, dùng chung một bộ đệm 14KB (`canvas`). Cả cảnh được vẽ lại cho từng dải, phần ngoài dải bị cắt bỏ. Dải không đổi thì không gửi.
- **Lệnh Bluetooth chạy ở luồng khác.** `onWrite()` chỉ xếp gói vào `inbox`. Mọi thay đổi dữ liệu diễn ra trong `loop()`. Giữ nguyên cách này để hai luồng không giẫm lên nhau.
- **Cá ký tự và cá vẽ dùng chung** cấu trúc `Fish` và hàm `place()`. `place()` uốn thân theo sóng từ đầu tới đuôi. App và web chép lại công thức này cho phần bơi thử.
- **Màu chồng nhau thì màu sáng thắng** (`glow()`), nên vẽ màu tối đè lên màu sáng sẽ không thấy.
- **Cá vẽ lớn dần:** bắt đầu ở 52% cỡ, ăn đủ `GROWN` = 30 hạt thì đạt 100%.

## Chỉnh nhanh

Ở mục "Chinh o day" đầu file: `FISH_COL`, `BUBBLE_COL`, `WEED_COL`, `FOOD_COL` (màu), `FISH_SIZE` (cỡ), `FISH_SPEED` (tốc độ), `STROKE` (độ dày nét).

## Dữ liệu lưu trên mạch

Dùng `Preferences`, vùng `glyphfish`, còn nguyên khi rút điện:

| Khoá | Nội dung |
|---|---|
| `view` | Hướng nhìn |
| `fish` | Số cá ký tự, 0 đến 3 |
| `f0`…`f5` | Dữ liệu 6 con cá vẽ |
| `fed` | Số hạt mỗi con đã ăn. Ghi khoảng một phút sau khi ăn để đỡ mòn flash, nên rút điện sớm có thể mất vài hạt |

## Giới hạn

| | Hiện tại |
|---|---|
| Bộ nhớ chương trình | 1.202.048 / 1.310.720 byte, **khoảng 92%** |
| RAM trống khi Bluetooth bật | Khoảng 106KB |

**Sắp hết chỗ cho chương trình.** Thêm tính năng lớn như WiFi thì vào Tools → Partition Scheme, chọn **Huge APP**. Một hướng khác là đổi sang thư viện NimBLE để giảm phần Bluetooth. Cả hai chưa thử trong dự án này.

## Kiểm tra không cần mạch

```
./firmware/simulator/check.sh
```

Cần Linux hoặc macOS có `g++` và `node`. Lệnh này:

- kiểm tra cú pháp cả ba sketch với thư viện giả trong `stub/`
- tạo cá bằng mã của bản web, đưa qua đúng code nhận lệnh của mạch
- chạy 60 giây mô phỏng rồi xuất ảnh ra `firmware/simulator/build/`
- gửi 100.000 gói rác để tìm lỗi bộ nhớ

Bộ này **không** phát hiện được thiếu RAM trên mạch, trùng tên với thư viện thật, hay tốc độ thật. Vẫn phải nạp thử và xem Serial Monitor.

Khi dùng thêm hàm mới của thư viện, bổ sung khai báo tương ứng vào `stub/`.
