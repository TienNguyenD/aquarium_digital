# Giao thức Bluetooth

Bluetooth Low Energy. Mạch là thiết bị ngoại vi, tên **Be Ca Escreen**, nhận một kết nối một lúc, không ghép đôi và không mã hoá.

**Sửa giao thức thì phải sửa cả ba nơi:**

- `firmware/Escreen_Fish_App/Escreen_Fish_App.ino`
- `lib/model/protocol.dart` và `lib/model/fish_art.dart`
- `docs/fish.js`

## UUID

| | UUID | Kiểu |
|---|---|---|
| Dịch vụ | `5b1e0001-7a3c-4c59-9d2e-0f15be0ca001` | |
| Lệnh | `5b1e0002-…` | Ghi, có hoặc không cần trả lời |
| Trạng thái | `5b1e0003-…` | Đọc |
| Sự kiện | `5b1e0004-…` | Thông báo |

Phần `…` giống UUID dịch vụ. Số 16 bit gửi byte thấp trước.

## Lệnh: điện thoại gửi mạch

| Byte đầu | Lệnh | Các byte sau |
|---|---|---|
| 1 | Thả thức ăn | `x` (0 trái, 255 phải), `số hạt` (tối đa 10) |
| 2 | Bắt đầu gửi cá | `tổng số byte` (16 bit) |
| 3 | Một mẩu dữ liệu cá | `số thứ tự` (từ 0), rồi dữ liệu |
| 4 | Gửi cá xong | `mã kiểm tra` (16 bit) |
| 5 | Vớt cá | `id` (16 bit) |
| 6 | Số cá ký tự | 0 đến 3 |

Mỗi gói tối đa 200 byte. Web luôn chia gói 20 byte cho chắc, app chia theo MTU, tối đa 180 byte.

Mã kiểm tra: bắt đầu từ 0, với mỗi byte thì `mã = (mã * 31 + byte) mod 65536`.

## Sự kiện: mạch báo điện thoại

Luôn 3 byte.

| Byte đầu | Ý nghĩa | Hai byte sau |
|---|---|---|
| 1 | Trạng thái đã đổi, hãy đọc lại | 0, 0 |
| 2 | Đã nhận cá | `id` (16 bit) |
| 3 | Từ chối cá | Mã lỗi: 1 bể đầy, 2 dữ liệu hỏng. Byte cuối là 0 |

## Trạng thái

```
[1] [số cá ký tự] [số cá vẽ tối đa] [số cá vẽ] rồi mỗi con: [id 16 bit] [lớn 0..100]
```

Byte đầu là phiên bản định dạng.

## Dữ liệu một con cá

```
[1] [id 16 bit] [số nét]
mỗi nét: [đỏ] [lục] [lam] [độ dày x10] [số điểm] rồi mỗi điểm: [x] [y]
```

- `x`, `y` là số có dấu 8 bit, 127 ứng với 50 đơn vị. Thân cá dài khoảng 96 đơn vị, **đầu ở phía x dương**, y dương là phía bụng.
- `id` do điện thoại chọn ngẫu nhiên, từ 1 đến 65534. Gửi lại id đang có trong bể thì thay hình và giữ mức lớn.
- Giới hạn: 24 nét, 180 điểm, 488 byte. Điện thoại tự bớt điểm (thuật toán Ramer–Douglas–Peucker) cho vừa.
