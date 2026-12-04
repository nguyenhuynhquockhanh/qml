# CAN và hiển thị của Cluster

Bản Cluster này dùng giao thức của ba node ECM, BCM và ADAS. Nó đọc CAN chuẩn
11 bit ở 125 kbit/s qua SocketCAN, giải mã trong C++ và đẩy giá trị vào QML qua
`EcuDataModel`. `QSocketNotifier` nhận sự kiện dữ liệu, mỗi lần xử lý tối đa 32
frame. Qt quản lý vòng lặp hiển thị.

| ID | Node phát | DLC / dữ liệu | Hiển thị | Hết hạn sau |
| --- | --- | --- | --- | ---: |
| `0x010` | ADAS | 1. Yêu cầu phanh tự động, `00` hoặc `01`. | Bật đèn phanh nếu nguồn ADAS hoặc nguồn ECM đang báo phanh. | 250 ms |
| `0x011` | ECM | 1. Trạng thái phanh tổng hợp, `00` hoặc `01`. | Từng nguồn có thời hạn riêng. Một nguồn gửi `00` chỉ xóa trạng thái của nguồn đó. | 250 ms |
| `0x021` | ECM | 2. `[RPM/10, km/h]`. | RPM = byte 0 × 10. Tốc độ = byte 1, từ 0 đến 240 km/h. ECM phát mỗi 50 ms. | 350 ms |
| `0x030` | ADAS | 6. `[mức trái, cm trái, mức trước, cm trước, mức phải, cm phải]`. | Nháy cùng một nhịp cho cả ba mức trong phạm vi 2–50 cm. Xa hơn hoặc `FF FF` tắt bên tương ứng. | 350 ms |
| `0x050` | BCM | 1. B0 ACC, B1 CC, B2 AEB. | Hiện REQUESTED khi BCM đã yêu cầu CC/ACC nhưng ADAS chưa xác nhận. | 500 ms |
| `0x051` | ADAS | 8. [version=4, CC, ACC, AEB, flags, set km/h, target km/h, reason]. | Hiện trạng thái thật theo byte 1–3, kèm lý do khi chờ, tạm dừng hoặc lỗi. ECM nhận lệnh điều khiển trực tiếp từ 020. | 500 ms |
| `0x060` | BCM | 1. `00` tắt, `01` trái, `04` phải, `07` hazard. | Cả hai mũi tên dùng cùng bộ định thời 400 ms mỗi pha, để hazard nháy đồng thời. | 350 ms |
| `0x070` | ECM | 8. `[nhiên liệu %, °C, ADC thấp, ADC cao, phanh chân, duty %, duty ga %, flags]`. Hai byte đầu có mã `FF` riêng. | Cung phụ E–F theo 0–100%, C–H theo 0–100 °C, mỗi đơn vị là 1 °C. | 2.500 ms riêng từng kênh |

`0x020` và `0x021` đều dài **2 byte**, theo thứ tự RPM/10 và km/h.
021 là phản hồi đo từ ECM. 020 là mục tiêu ADAS; `FF FF` trả quyền về ADC ga,
`00 00` yêu cầu mục tiêu 0, còn phanh tự động đi qua 010. 050 cho biết lựa chọn
ACC/CC; ECM chỉ nhận mục tiêu tự điều khiển khi có lựa chọn tương ứng.
Hai ID 022/023 vẫn được bỏ.

Thông tin phục vụ bàn đạp, HOLD và hủy CC nằm trong trạng thái ECM 070,
phát mỗi 50 ms. Byte 2–3 là ADC 12 bit little-endian, byte 4 phanh chân,
byte 5 duty đang áp dụng, byte 6 duty yêu cầu từ ga. Byte 7 có bit 0 ADC hợp lệ,
bit 1 encoder hợp lệ, bit 2 phanh chân hợp lệ. BCM chỉ dùng byte phanh khi
bit 2 bật; ADC hỏng không che được thao tác phanh. Cluster đọc hai byte đầu
cho xăng/nhiệt và cũng hỗ trợ định dạng 070 hai byte cũ để hiển thị.

Nhấn CC dưới 30 km/h hoặc khi 021 quá 300 ms không có mẫu hợp lệ sẽ bị BCM
từ chối. Nút tắt CC luôn được chấp nhận. REQUESTED chỉ thể hiện lựa chọn
đang chờ ADAS xác nhận. Nếu không có 051, sau 500 ms màn hình hiện
**ADAS OFFLINE**, không tiếp tục báo REQUESTED vô thời hạn.
051 phiên bản 4 lý do 14 báo **FAULT · STARTUP**, số lỗi khởi động ở byte 5.

Cluster nhận 051 phiên bản 1–4. ECM dùng 270 RPM tương ứng 240 km/h.
208 RPM được truyền `021#15B9`, hiển thị 210 RPM do lượng tử hóa và 185 km/h.
Cluster lấy trực tiếp byte km/h.

Bốn đại lượng RPM, km/h, mức xăng và nhiệt độ dùng trung vị của ba mẫu gần nhất
cho từng kênh. Mẫu đầu sau khi kết nối hoặc hết hạn hiển thị ngay. Một số 0 đơn lẻ
được lọc như các mẫu khác, hai mẫu 0 liên tiếp đưa đồng hồ về 0. Byte ngoài khoảng
0–100 trong `0x070` bị bỏ qua riêng cho kênh đó. Một khung thiếu nhiên liệu vẫn
có thể cập nhật nhiệt độ. Nếu một kênh quá 2,5 giây không có mẫu hợp lệ, ẩn vạch
của kênh đó. Vùng đỏ ở 0–15% nhiên liệu và 88–100 °C nước làm mát.

Điểm mù dùng hai cặp trái/phải, đối chiếu mức với cm theo ADAS. Mức 1 là 2–10 cm, mức 2 là trên 10 đến 20 cm, mức 3 là trên 20 đến 50 cm. Mức 0 là đường trống trên 50 cm. Các số mức được sắp theo thiết kế mới, mức 1 gần nhất. Mỗi bên độc lập.
Sáu đèn phụ không có tín hiệu điều khiển được ẩn. Hai đèn phanh chỉ sáng khi
trạng thái OR đang bật. Khi dữ liệu quá hạn, số RPM, tốc độ và tầm chạy hiện
`—` theo nhóm tương ứng. Giá trị 0 hợp lệ vẫn hiển thị là 0.

## Tầm chạy, giờ và trạng thái ADAS

- **Tầm chạy ước tính** = `làm tròn((nhiên liệu % / 100) × dung tích bình (L) × 100 / mức tiêu thụ (L/100 km))`.
  Mặc định mô hình dùng 45 L và 7 L/100 km. Ví dụ 62% cho khoảng 399 km.
  Đổi thông số bằng `ECU_TANK_LITERS` và `ECU_FUEL_L_PER_100_KM`.
- **Giờ và ngày** lấy đồng hồ hệ điều hành của Pi, theo múi giờ đã cấu hình.
  Dùng `timedatectl status` để kiểm tra. Ví dụ cài múi giờ Việt Nam bằng
  `sudo timedatectl set-timezone Asia/Ho_Chi_Minh`.
- **Trạng thái ADAS** nằm cạnh số D. Chẳng hạn `CC / ACTIVE` cho biết CC đang
  hoạt động, `ACC / CRAWL` cho biết đang bám đuôi với mục tiêu 30 km/h. `ACC / FREE` dùng 50 km/h khi trên 50 cm, `ACC / STOP` đếm 3 giây dừng, `ACC / HOLD` chờ cú nhích ga mới. Trạng thái `CC / CANCELLED · DRIVER ACCEL` cho biết người lái đã đạp ga vượt ngưỡng và CC được hủy, và `CC / STANDBY · SPEED RANGE`
  cho biết tốc độ chưa đủ điều kiện. AEB WARNING, BRAKING và RECOVERY được ưu tiên
  hiển thị. Nếu mất cả yêu cầu BCM và trạng thái ADAS, mục này hiện `ADAS / —`.

## Chạy trên Raspberry Pi

Build lại `BasicApp.pro` bằng Qt 5.15 kit của Pi sau khi cập nhật mã nguồn.

```sh
sudo ip link set can0 down
sudo ip link set can0 type can bitrate 125000 listen-only on
sudo ip link set can0 up
ip -details -statistics link show can0
/home/ras/BasicApp/bin/BasicApp -platform eglfs
```

Nếu dùng dịch vụ `cau_hinh_can0.service` sẵn có, bật dịch vụ để cấu hình
`can0` khi khởi động. Bản thân Cluster chỉ nhận frame. Ở chế độ listen-only,
cần có node CAN đang hoạt động khác để ACK frame từ node gửi.
`ECU_CAN_INTERFACE` chọn interface khác khi cần test. Bộ nhận thử kết nối
lại mỗi 2 giây khi chưa bind được hoặc khi socket báo mất kết nối.

## Frame mẫu để thử trên mô hình

| Frame hex | Kết quả |
| --- | --- |
| `010#01`, sau đó `011#00` | Hai đèn phanh sáng trong thời gian nguồn ADAS còn hiệu lực. |
| `010#00`, `011#01` | Hai đèn phanh sáng theo ECM. Gửi `011#00` để tắt. |
| `021#15B9` | 210 RPM, 185 km/h. |
| `030#0328020F0105` | Nháy điểm mù ở cả hai bên (40 cm trái, 5 cm phải). |
| `060#01`, `060#04`, `060#07`, `060#00` | Trái, phải, hazard cùng pha, tắt. |
| `070#3E508006003C4107` | 62% nhiên liệu, 80 °C nước làm mát, tầm chạy khoảng 399 km. |
| `070#FF508006003C4107` lặp | Nhiệt độ cập nhật. Tầm chạy hiện `—` sau 2,5 s kể từ mẫu xăng hợp lệ cuối. |
| `050#06` rồi `051#0402000101323200` | Yêu cầu CC rồi CC ACTIVE. |
| `051#0400010520000006` | ACC STANDBY, lý do FRONT SENSOR. |
| `051#040000052002000E` | ADAS FAULT · STARTUP, lỗi khởi động 2 tại byte 5. |

Phát lặp các frame khi cần quan sát nhiều chu kỳ nháy và ngừng phát để kiểm tra
hết hạn. Có thể chạy bộ kiểm thử C++ với Qt 5 trên Linux từ thư mục `BasicApp`:

```sh
moc ma_nguon/du_lieu_cum_dong_ho.h -o /tmp/moc_cluster_ecu.cpp
g++ -std=c++11 -fPIC $(pkg-config --cflags Qt5Core) \
  tests/kiem_thu_giai_ma_can.cpp ma_nguon/giai_ma_can.cpp \
  ma_nguon/du_lieu_cum_dong_ho.cpp /tmp/moc_cluster_ecu.cpp \
  -o /tmp/kiem_thu_cluster $(pkg-config --libs Qt5Core)
/tmp/kiem_thu_cluster
```
