# Phần cứng

## Mạch

Escreen ESP32 1.47", bán tại Việt Nam.

| | |
|---|---|
| Module | ESP32-WROOM-32D (chip ESP32-D0WD-V3), 2 nhân, 240MHz |
| Bộ nhớ | Flash 4MB, SRAM 520KB, **không có PSRAM** |
| Màn hình | IPS ST7789, 172x320 |
| Chip nạp | CH340K |
| Nút | BOOT (GPIO0) và RST |
| Không có | Cảm ứng, cảm biến nghiêng, LED người dùng |

## Chân đang dùng

| Chức năng | GPIO |
|---|---|
| Màn hình SDA (MOSI) | 23 |
| Màn hình SCK | 18 |
| Màn hình CS | 15 |
| Màn hình DC | 2 |
| Màn hình RST | 4 |
| Đèn nền (BLK), mức cao là sáng | 27 |
| Nút BOOT, nhấn là mức thấp | 0 |

- GPIO2 là chân DC của màn hình, **không phải LED**. Sketch nháy LED thông thường sẽ không thấy gì sáng.
- Chân 18 và 23 có đưa ra ngoài nhưng dùng chung với màn hình, chỉ dùng cho thiết bị SPI.
- Theo shop, các chân đưa ra ngoài còn lại dùng tự do. D21 và D22 hợp để gắn cảm biến I2C.
- Màn hình rộng 172 điểm trong khi ST7789 có 240 cột, nên thư viện cần độ lệch cột **34**.

## Khối kính và hướng hiển thị

Khối kính tách tia đặt trên màn hình phản chiếu hình ra mặt trước, nên hình bị **lật gương và xoay ngang**. ST7789 tự quét ngược được, firmware chỉ cần chọn `rotation`:

| Cách nhìn | `rotation` |
|---|---|
| Qua khối kính, USB bên phải (mặc định) | 7 |
| Qua khối kính, USB bên trái | 5 |
| Nhìn thẳng màn hình, USB bên phải | 1 |

Cảnh luôn được vẽ ngang 320x172. Hai mép ngang có thể bị cạnh kính che, nên cá được giữ cách mép `EDGE` = 22 điểm.

Khối kính đang dùng cạnh khoảng 30mm (ước lượng từ ảnh). Nên bóc miếng dán bảo vệ trên màn hình vì mép miếng dán hiện rõ trong kính. **Nền đen** cho hiệu ứng tốt nhất, vì phần đen gần như trong suốt.
