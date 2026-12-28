# CAN và hiển thị của Cluster

Bản Cluster này dùng giao thức của ba node ECM, BCM và ADAS. Nó đọc CAN chuẩn
11 bit ở 125 kbit/s qua SocketCAN, giải mã trong C++ và đẩy giá trị vào QML qua
`EcuDataModel`. Thread `CAN receive` sở hữu socket và `QSocketNotifier`, mỗi lần
xử lý tối đa 32 frame. Decoder, bộ lọc trung vị và timeout chạy trong thread này.
Một buffer snapshot cố định truyền bản sao sang GUI mỗi 33 ms (khoảng 30 Hz).
Qt Quick dùng OpenGL ES để vẽ trên GPU.

Lần mất toàn bộ CAN sau khi đảo ga ngày 11/12/2026 đã đọc trực tiếp được
MCP2515 về Configuration (`CANSTAT=80`, `CANCTRL=87`, timing/interrupt=0),
trong khi driver vẫn báo Listen-only. Xem [bằng chứng và giới hạn kết luận](CHAN_DOAN_MAT_CAN_20261211.md).
Đổi EMA không thay cho việc xử lý nguyên nhân chip mất cấu hình.
Lần lỗi 18:10 cùng ngày là driver báo BUS-OFF và chip báo Sleep, timing vẫn còn;
xem [phép kiểm tra BUS-OFF riêng](CHAN_DOAN_BUSOFF_20261211.md). Không gộp hai trạng thái này.

| ID | Node phát | DLC / dữ liệu | Hiển thị | Hết hạn sau |
| --- | --- | --- | --- | ---: |
| `0x010` | ADAS | 1. Yêu cầu phanh tự động, `00` hoặc `01`. | Bật đèn phanh nếu nguồn ADAS hoặc nguồn ECM đang báo phanh. | 250 ms |
| `0x011` | ECM | 1. Trạng thái phanh tổng hợp, `00` hoặc `01`. | Từng nguồn có thời hạn riêng. Một nguồn gửi `00` chỉ xóa trạng thái của nguồn đó. | 250 ms |
| `0x021` | ECM | 2. `[RPM/10, km/h]`. | RPM = byte 0 × 10. Tốc độ = byte 1, từ 0 đến 240 km/h. ECM phát mỗi 50 ms. Giữ số cuối khi hụt gói ngắn. | Freshness 350 ms; giữ số tối đa 5 s |
| `0x030` | ADAS | 6. `[mức trái, cm trái, mức trước, cm trước, mức phải, cm phải]`. | Nháy cùng một nhịp cho cả ba mức trong phạm vi 2–50 cm. Cặp giữa điều khiển icon cảnh báo phía trước màu vàng. Xa hơn hoặc `FF FF` tắt cảm biến tương ứng. | 350 ms |
| `0x050` | BCM | 1. B0 ACC, B1 CC, B2 AEB. | Chọn nhãn CC/ACC/AEB; chưa xác nhận thì chữ mờ. | Freshness 500 ms |
| `0x051` | ADAS | 8. [version=4, CC, ACC, AEB, flags, set km/h, target km/h, reason]. | Xác nhận chế độ và ưu tiên AEB khi phanh/phục hồi. Không còn dòng mã lý do dưới nhãn. ECM nhận lệnh điều khiển trực tiếp từ 020. | Freshness 500 ms |
| `0x060` | BCM | 1. `00` tắt, `01` trái, `04` phải, `07` hazard. | Hai mũi tên và icon hazard cam dùng cùng bộ định thời 400 ms mỗi pha. Icon hazard bật theo bit 1 của frame hợp lệ `07`. | 350 ms |
| `0x070` | ECM | 8. `[nhiên liệu %, °C, ADC thấp, ADC cao, phanh chân, duty %, duty ga %, flags]`. Hai byte đầu có mã `FF` riêng. | Cung phụ E–F theo 0–100%, C–H theo 0–100 °C, mỗi đơn vị là 1 °C. | 2.500 ms riêng từng kênh |

`0x020` và `0x021` đều dài **2 byte**, theo thứ tự RPM/10 và km/h.
021 là phản hồi đo từ ECM. 020 là mục tiêu ADAS; `FF FF` trả quyền về ADC ga,
`00 00` yêu cầu mục tiêu 0, còn phanh tự động đi qua 010. 050 cho biết lựa chọn
ACC/CC; ECM chỉ nhận mục tiêu tự điều khiển khi có lựa chọn tương ứng.
Hai ID 022/023 vẫn được bỏ.

Thông tin phục vụ bàn đạp, HOLD và hủy CC nằm trong trạng thái ECM 070,
phát mỗi 50 ms. Byte 2–3 là ADC 12 bit little-endian, byte 4 phanh chân,
byte 5 duty đang áp dụng, byte 6 là thang ga cũ để kiểm tra hủy CC.
ECM dùng PI bám tốc độ yêu cầu từ biến trở hoặc 020. Byte 7 có bit 0 ADC hợp lệ,
bit 1 encoder hợp lệ, bit 2 phanh chân hợp lệ. BCM chỉ dùng byte phanh khi
bit 2 bật; ADC hỏng không che được thao tác phanh. Cluster đọc hai byte đầu
cho xăng/nhiệt và cũng hỗ trợ định dạng 070 hai byte cũ để hiển thị.

Nhấn CC dưới 30 km/h hoặc khi 021 quá 300 ms không có mẫu hợp lệ sẽ bị BCM
từ chối. Nút tắt CC luôn được chấp nhận. Cluster chỉ trình bày chế độ và dữ liệu;
không phát lệnh điều khiển hoặc thay timeout an toàn của các node STM32.
051 phiên bản 4 lý do 14 là lỗi khởi động, số lỗi ở byte 5; dữ liệu này còn trong
model/log để debug, nhưng không còn hiện mã chữ nhỏ trên màn hình.

Cluster nhận 051 phiên bản 1–4. Với JGB37-520, ECM quy đổi 1000 RPM trục ra
thành 240 km/h mô phỏng. Đồng hồ phải hiển thị 0–1200 RPM, mỗi vạch chính
200 RPM, vùng đỏ từ 1000 RPM. Thang vẽ nằm trong `qml/Cum_hai_dong_ho.qml`.
ECM làm tròn hai byte độc lập. Ví dụ 208,33 RPM cho `021#1532`, hiển thị
210 RPM và 50 km/h. Cluster luôn lấy trực tiếp byte km/h, kể cả với log cũ.

Bốn đại lượng RPM, km/h, mức xăng và nhiệt độ dùng trung vị của ba mẫu gần nhất
cho từng kênh. Mẫu đầu sau khi kết nối hoặc hết hạn hiển thị ngay. Một số 0 đơn lẻ
được lọc như các mẫu khác, hai mẫu 0 liên tiếp đưa đồng hồ về 0. Byte ngoài khoảng
0–100 trong `0x070` bị bỏ qua riêng cho kênh đó. Một khung thiếu nhiên liệu vẫn
có thể cập nhật nhiệt độ. Nếu một kênh quá 2,5 giây không có mẫu hợp lệ, ẩn vạch
của kênh đó. Vùng đỏ ở 0–15% nhiên liệu và 88–100 °C nước làm mát.

Điểm mù dùng hai cặp trái/phải; cảnh báo phía trước dùng cặp giữa. Cả ba đối chiếu mức với cm theo ADAS. Mức 1 là 2–10 cm, mức 2 là trên 10 đến 20 cm, mức 3 là trên 20 đến 50 cm. Mức 0 là đường trống trên 50 cm. Các số mức được sắp theo thiết kế mới, mức 1 gần nhất. Mỗi cảm biến độc lập; cặp mức/cm không khớp không bật icon đó. Mất frame 030 quá 350 ms tắt cả ba cảnh báo.
Hai ô phụ trước đây dành cho battery/seatbelt nay là hazard cam và cảnh báo phía trước vàng hổ phách. Bốn đèn phụ chưa có tín hiệu điều khiển tiếp tục được ẩn. Hai đèn phanh chỉ sáng khi
trạng thái OR đang bật. Khi dữ liệu quá hạn, số RPM, tốc độ và tầm chạy hiện
`—` theo nhóm tương ứng (riêng RPM/tốc độ có thời gian giữ số 5 giây như dưới).
Giá trị 0 hợp lệ vẫn hiển thị là 0.

Vạch đứt giữa đường trượt từ chân trời về phía xe khi km/h nhận từ 021 lớn hơn 0.
Tốc độ hiệu ứng là `3 × (0,1 + 2,7 × km/h ÷ 240)` khoảng vạch mỗi giây,
giữ nhịp 8,4 khoảng vạch/giây ở 240 km/h dù thay động cơ.
Chuyển động dùng giá trị còn hợp lệ để hiển thị (giữ 5 giây), không dừng
theo freshness 350 ms. Khi tốc độ về 0 hoặc hết hạn giữ số, vạch
giảm tốc mềm rồi đứng tại pha hiện tại. Đổi tốc độ không đặt lại pha chuyển động.
Tốc độ được làm mềm với hằng số thời gian 300 ms và tích phân theo elapsed-time;
bảy hình chữ nhật nhỏ cập nhật mỗi 16 ms, độc lập nhịp CAN. Nền/viền dùng shader GPU.

Hai ảnh nền trong suốt nằm ở `images/warning-hazard.png` và
`images/warning-front-proximity.png`, đã thêm vào tài nguyên và danh sách deploy.
Icon trước vẫn là ảnh theo mẫu người dùng: tam giác và hai đầu xe, nền trong suốt.
Hazard dùng tam giác chấm than tương tự phần cảnh báo phía trước, từ Lucide
([nguồn SVG 0.468.0](https://cdn.jsdelivr.net/npm/lucide-static@0.468.0/icons/triangle-alert.svg)),
viền tăng từ 2 lên 2,8, góc bo và màu `#ff982a` trùng màu chính icon phanh,
không còn nền đỏ/chi tiết trắng.
SVG/giấy phép giữ trong `images/`; PNG và ARGB được chuẩn bị trên desktop.
Hệ số kích thước ở đầu `qml/Cum_bieu_tuong_canh_bao.qml`:
`brakeIconScale=1.5`, `hazardIconScale=1.5` (22→33 px),
`frontWarningIconScale=2.5` (18→45 px). Mọi icon giữ nguyên tâm và opacity 0,78.
Icon trước được căn giữa ô cũ, không clip ở biên ô. Các icon khác giữ kích thước cũ.
Hai icon điểm mù trên cùng hiển thị 40×40 (gần mức 42×42 ban đầu) để giữ rõ
chi tiết, giữ nguyên tâm và logic nháy. Hazard/cảnh báo trước giữ kích thước nhỏ.

## Làm mượt số và cung đồng hồ

`qml/Gia_tri_hien_thi_muot.qml` tạo giá trị trình bày riêng cho mỗi đồng hồ.
`Dong_ho.qml` dùng cùng `displayedValue` cho số giữa và tiến độ cung sáng,
thay vì lấy thẳng mẫu CAN. Bản v8 thay `SmoothedAnimation` bằng bộ lọc trung bình
mũ (EMA) chạy mỗi 16 ms, độc lập nhịp CAN. Speed được đặt trọng số mới 0.05
trong `qml/Cum_hai_dong_ho.qml` để số/cung tăng chậm hơn; RPM giữ mặc định 0.10:

```text
Speed: y = 0,95 × y_cũ + 0,05 × giá_trị_đích
RPM:   y = 0,90 × y_cũ + 0,10 × giá_trị_đích
```

`newSampleWeight` là trọng số mới, trọng số cũ luôn bằng `1-newSampleWeight`.
Đồng hồ speed override 0.05 qua alias của `Dong_ho.qml`; muốn chỉnh riêng speed
thì sửa dòng `newSampleWeight` trong phần `speedGauge` ở `Cum_hai_dong_ho.qml`.
Với bước nhảy giữ nguyên đích, speed đạt 90% đích sau khoảng 0,72 giây,
RPM sau khoảng 0,35 giây. Giảm trọng số mới nữa sẽ mượt hơn và phản ứng chậm hơn.
Giá trị lưu bằng số thực, chỉ làm tròn khi vẽ chữ. Không tăng độ phân giải
Canvas hay nhân số nguyên để làm mượt.

Để nhịp Timer dao động không đổi đáp ứng, hệ số thực là
`alpha = 1-(1-newSampleWeight)^(elapsedMs/16)`; bước elapsed giới hạn 100 ms
để một lần GUI bị trễ không làm số nhảy ngay tới đích. Khi còn sai lệch dưới
0,05% toàn thang, chốt đúng đích và tắt Timer. Mẫu mới chỉ cập nhật đích;
không restart bộ lọc hay đặt số về 0. Đảo ga sẽ tiến về đích mới ngay, không
overshoot. Chỉ giá trị hiển thị và uniform của cung thay đổi; không thêm thread,
Canvas hay chuyển đổi ảnh khi vẽ.

Hai thanh nhiên liệu/nhiệt độ nước cũng dùng EMA 95% cũ + 5% mới mỗi 16 ms.
Chỉnh riêng qua `subNewSampleWeight: 0.05` ở phần `speedGauge` (nhiên liệu)
và `rpmGauge` (nhiệt độ nước) trong `qml/Cum_hai_dong_ho.qml`.
`Dong_ho.qml` lọc trên thang 0–100 rồi đổi về tiến độ cung 0–1, để bước nhỏ
1%/1°C vẫn đi qua giá trị trung gian. Cung và đầu cung dùng cùng tiến độ đã lọc.
Tính hợp lệ của từng thanh độc lập với speed/RPM: thiếu dữ liệu thì ẩn cung
và dừng lọc ngay; dữ liệu trở lại tiếp tục từ vị trí đang giữ. Màu đầu cung báo
xăng thấp/nước nóng vẫn dựa trên giá trị CAN thật để không đợi EMA qua ngưỡng.

Đây chỉ là nội suy hiển thị: decoder, buffer, giá trị RPM/km/h thật và ODO
không đổi. Khi hết hạn 5 giây, số thành `—` và nội suy dừng ngay; có dữ liệu
hợp lệ trở lại thì tiếp tục từ vị trí đã giữ. `motionFresh` hết 350 ms không
restart hiệu ứng. Vạch đường dùng `dashSpeedMultiplier=3.0` ở đầu
`qml/Canh_duong.qml`, nhanh thêm 1,5 lần so với hệ số 2.0 của bản v8.
Hằng số làm mềm vẫn 300 ms để khi thốc ga, vạch tăng tốc từ từ.

## Tầm chạy, giờ và trạng thái ADAS

- **Tầm chạy ước tính** = `làm tròn((nhiên liệu % / 100) × dung tích bình (L) × 100 / mức tiêu thụ (L/100 km))`.
  Mặc định mô hình dùng 45 L và 7 L/100 km. Ví dụ 62% cho khoảng 399 km.
  Đổi thông số bằng `ECU_TANK_LITERS` và `ECU_FUEL_L_PER_100_KM`.
- **Giờ và ngày** lấy đồng hồ hệ điều hành của Pi, theo múi giờ đã cấu hình.
  Dùng `timedatectl status` để kiểm tra. Ví dụ cài múi giờ Việt Nam bằng
  `sudo timedatectl set-timezone Asia/Ho_Chi_Minh`.
- **ODO mô phỏng** tăng theo `km/h × thời gian / 3.600.000` (thời gian ms),
  cập nhật mỗi 200 ms và hiện một chữ số thập phân. Mốc đầu 12580,0 km, reset
  khi khởi động lại app; chưa lưu flash. Chỉ tích lũy khi `motionFresh=true`,
  dừng khi tốc độ 0 hoặc thiếu mẫu 021 quá 350 ms. Giữ số cũ không tạo thêm km.
  Giới hạn bước thời gian 1 giây để tránh cộng quãng đường giả khi clock/suspend nhảy.
- **Chế độ ADAS** cạnh D chỉ còn `CC`, `ACC`, `AEB` (hoặc `ADAS` khi tắt/chưa biết).
  Ưu tiên lựa chọn BCM; nếu thiếu 050 thì dùng CC/ACC đang báo trong 051, kể cả
  suspended/fault để không đổi nhầm sang AEB. Chữ sáng khi trạng thái ADAS xác
  nhận CC active, ACC cruise/follow/override/stopped/hold hoặc AEB monitor/warning/braking/recovery;
  chữ mờ khi đang chờ, lỗi hoặc giữ nhãn cũ. Nhãn không phải lệnh điều khiển motor.
  AEB WARNING không lấn nhãn CC/ACC. AEB BRAKING/RECOVERY ưu tiên ngay; BRAKING đỏ.
  Đổi chế độ thường đợi ổn định 150 ms. Thiếu cả 050 và 051 giữ nhãn mờ tối đa
  5 giây kể từ khi cả hai quá hạn rồi về `ADAS`; không nhấp nháy `ADAS OFFLINE`.
  051 v4 còn kiểm tra flags không có bit dành riêng, set/target ≤240, reason ≤14.
  Không thể phát hiện mọi frame sai nhưng vẫn nằm trong miền giá trị hợp lệ.

## Giữ số qua khoảng hụt CAN

`motionFresh` thể hiện mẫu 021 chưa quá 350 ms; `motionValid` thể hiện có số còn
trong thời hạn hiển thị. Khi thiếu mẫu ngắn, buffer vẫn chứa nguyên cặp RPM/km/h
cuối, QML không xóa số hoặc cung sáng. Vạch đường tiếp tục theo số đang giữ;
chỉ ODO dừng theo freshness để không cộng quãng đường từ dữ liệu cũ.
Đến 5 giây tính từ frame 021 hợp lệ cuối mới xóa thành `—`; gói bị từ chối không
gia hạn timer. Reconnect socket không xóa sớm số đang giữ và không gia hạn 5 giây.
Mẫu đầu sau khoảng hụt đặt lại bộ lọc trung vị để cập nhật ngay giá trị đích;
lớp trình bày vẫn quét mượt từ số đang hiển thị tới đích mới.
Hai mốc nằm ở `staleFastTelemetryMs` và `motionDisplayHoldMs` trong nguồn CAN.

Đo thụ động 45,06 giây trên Pi ngày 11/12/2026, trước khi thay binary: có 4.613
frame; khoảng cách kernel giữa hai 021 lên tới 2300,5 ms, 051 tới 2600,4 ms,
070 tới 2400,6 ms. Toàn bus không có khoảng trống lớn hơn 61,6 ms; 050 tối đa
200 ms. Probe không rơi hàng đợi; `rx_dropped` giữ 4192, không tăng trong lượt đo.
Có ID ngoài giao thức `110` (3 frame), `000` (1 frame). Log gốc trên Pi:
`/home/ras/BasicApp/chan_doan_hien_thi_20261211/{frames,timeline}.jsonl`.
Đây là bằng chứng hụt theo ID trước QML, chưa xác định được do node phát,
SPI/MCP2515 hay tín hiệu điện. Giữ số khắc phục nhấp nháy hiển thị; không sửa
nguyên nhân hụt frame và không thay dữ liệu mới bằng dữ liệu cũ cho ADAS controller.

ACC chốt tốc độ đo khi bật. Ở mức trước 0, tăng ga tạm thời vẫn giữ ACC sáng
(051 byte 2 bằng 4). Mức 3 giới hạn 30 km/h, mức 2 hoặc 1 yêu cầu dừng.
STOP đạt 3 giây chuyển HOLD và chờ tăng ga mới khi đã hết mức 1/2.
AEB/timeout/phanh có thể chặn ACC
và cần OFF để chọn lại. Hai bộ kiểm thử host của firmware (`test_acc_aeb.py`,
`test_center_buzzer.py`) đạt, chưa phải xác nhận điều khiển motor thật.

Binary `buffered-motion-v5` đã chạy thử trực tiếp trên Pi bằng EGLFS: preflight
và cửa sổ dùng Broadcom V3D 4.2.14.0 / OpenGL ES 3.1, QML nạp sau 278 ms,
khung đầu swap sau 314 ms. Bản cũ được giữ tại
`/home/ras/BasicApp/BasicApp.before-buffered-v5-20261211-133302`; log bản mới ở
`/home/ras/BasicApp/cluster_buffered_v5.log`. Không đổi boot, SPI hoặc listen-only.
Sau 110 giây chạy với tốc độ/RPM đầu vào bằng 0, log có 21 lần hết freshness
nhưng 0 lần hết thời hạn giữ số, 0 lỗi tải ảnh/QML được ghi nhận; tiến trình còn
chạy, CPU trung bình 1,6%. Đây chưa phải phép đo tải khi xe/animation đang chạy.
can0 vẫn ERROR-ACTIVE/LISTEN-ONLY, TX=0, rx_dropped không tăng. Capture sau sửa
nằm tại `/home/ras/BasicApp/chan_doan_buffered_v5_20261211`.

## Dải sáng trên bốn đồng hồ

Speed/RPM và hai cung xăng/nhiệt độ dùng vùng vành khăn có độ rộng, thay cho
nét stroke tròn mảnh. `qml/Vung_sang_cung.qml` dùng
[ShaderEffect của Qt 5.15](https://doc.qt.io/archives/qt-5.15/qml-qtquick-shadereffect.html)
để tính hình cung và chuyển màu trên GPU, thay cho việc dựng lại path bằng CPU:
xanh đậm mờ ở phía tâm, xanh sáng ở mép ngoài. Một vệt hướng tâm hẹp đánh dấu
đầu quét. Ở bố cục 1024 × 600, dải chính rộng khoảng 22 px, dải phụ khoảng 11 px.
Vạch chia dùng các Rectangle trong scene graph, chữ dùng Text.QtRendering và
nằm trên lớp sáng. Không còn Canvas hay callback paint trong giao diện.

Vùng sáng chạy từ mức thấp tới giá trị hiện tại. Phần chưa đạt chỉ có nền mờ.
Xăng có vùng đỏ 0–15% phía E, nhiệt độ có vùng đỏ 88–100 °C phía H.
Đầu quét có bề rộng cố định nên 1 °C vẫn nhìn thấy; giá trị 0 hợp lệ có đầu quét
ở mốc đầu. Khi dữ liệu quá hạn, ẩn phần sáng giá trị và đầu quét, giữ thang nền.
Thang đo, bộ lọc và cách giải mã CAN giữ nguyên. Không có ảnh mới hoặc thư viện
hiệu ứng blur cần cài thêm cho thay đổi này.

## Đo phân biệt SPI và đầu phát 021 ngày 11/12/2026

Phạm vi đã thực hiện: chỉ có Pi/MCP2515; không có bộ CAN thứ hai và người dùng
không thể nối SWD vào ECM lúc này. Không nạp firmware, không dùng GPIO debug,
không sửa boot hoặc giao diện. Người dùng đồng ý thử SPI tạm thời và khôi phục
10 MHz. Các phép đổi pha có ngắt can0 vài giây; kết thúc trả về listen-only,
125 kbit/s. BasicApp vẫn là tiến trình cũ, chỉ đọc CAN.

### Phép thử SPI A/B/A/B

Mỗi pha ghi 45 giây bằng socket CAN độc lập và trace SPI kernel cùng lúc.
Pha đầu reprobe SPI ở cùng 10 MHz để tách tác động reset khỏi đổi clock.
Các sự kiện `spi_setup` xác nhận driver thực sự nhận mức max_speed_hz tương ứng.

| Pha | SPI | Frame 021 nhận được | Khoảng cách 021 lớn nhất | Số khoảng hụt >350 ms |
| --- | ---: | ---: | ---: | ---: |
| A, reset đối chứng | 10 MHz | 493 | 649,95 ms | 23 |
| B | 1 MHz | 502 | 599,96 ms | 20 |
| A lặp | 10 MHz | 453 | 649,96 ms | 20 |
| B lặp | 1 MHz | 464 | 799,94 ms | 23 |

Đây là số frame *nhận được*, không phải bộ đếm số lần ECM thực sự phát thành công.
Trong bốn pha, cả 18.281 frame SocketCAN khớp chính xác nội dung và thứ tự với
phần đầu trace đọc bộ đệm MCP2515; mỗi pha có thêm một giao dịch SPI cuối sau
mốc đóng socket. Trace không overrun; socket, driver không báo dropped/overrun.
Không thấy bit unimplemented SIDL[2]/DLC[7] bị đọc thành 1. DLC[5:4] là RB1/RB0,
không dùng chúng làm bằng chứng lỗi SPI.

Kết quả không ủng hộ clock SPI 10 MHz quá cao là nguyên nhân chính: giảm 10 lần
không giải quyết mất 021. So sánh từ dữ liệu đã đọc trên MISO đến SocketCAN loại
trừ rơi thêm frame trong đường phần mềm ở các đoạn đo; nó không tự chứng minh
mọi mức điện trên SPI đều đạt chuẩn ở mọi điều kiện.

### Loopback nội bộ, tách khỏi tín hiệu CAN ngoài

Ở SPI 10 MHz, MCP2515 loopback trả đúng 1.000/1.000 frame, không timeout/sai byte,
trong 5,000 giây. Mỗi frame dùng ID thử `7A1`, số thứ tự và 4 byte ngẫu nhiên.
Đã tắt `CAN_RAW_LOOPBACK` ở socket gửi để echo phần mềm không thể làm test đạt;
trace xác nhận đủ 1.000 lần READ_RX_BUFFER chứa đúng ID thử từ chip.
Theo [datasheet MCP2515, phần 10.4](https://www.microchip.com/content/dam/mchp/documents/APID/ProductDocuments/DataSheets/MCP2515-Family-Data-Sheet-DS20001801K.pdf#page=60),
loopback không phát ra chân TXCAN, kể cả ACK/error flag. Test kết thúc đã trả
listen-only và không để chế độ loopback bật. Bộ đếm TX của interface có thể tăng
do phép thử nội bộ này; không dùng riêng bộ đếm TX để kết luận có phát lên dây CAN.

### Cờ lỗi bản tin có bật mới trên mạng thật

Trace trên mạng thật đọc CANINTF = `80/81/82`, EFLG = `00`: bit MERRF đã bật.
Ở pha A đối chứng và B lặp, sau lệnh reset chip `C0`, trace đọc được MERRF=0,
sau đó thấy 0→1 lần lượt trong 1,49 ms và 1,10 ms. Vì vậy đây không chỉ là
một cờ còn lưu từ trước phiên debug. Trong giai đoạn loopback, CANINTF có các
giá trị `00/04/05`, không có MERRF; các lần đọc `80/81` đầu log là trước khi vào
loopback và không được tính là lỗi của loopback.

[Datasheet, phần 7.4](https://ww1.microchip.com/downloads/en/DeviceDoc/MCP2515-Family-Data-Sheet-DS20001801K.pdf#page=51)
định nghĩa MERRF là lỗi khi truyền/nhận bản tin. Nó là cờ giữ lại đến khi được
xóa, không phải số lỗi; 10.000 lần đọc cờ bật không có nghĩa 10.000 lỗi mới.
Pi đang listen-only nên quan sát này hướng đến lỗi nhận bản tin tại MCP2515.
Không thể từ cờ này suy ra riêng đó là CRC, bit stuffing, form error hay frame 021.
Listen-only còn nhận cả bản tin không hợp lệ và tắt/reset bộ đếm error theo
[phần 10.3](https://ww1.microchip.com/downloads/en/DeviceDoc/MCP2515-Family-Data-Sheet-DS20001801K.pdf#page=59),
nên `ip` báo bus-errors=0/EFLG=0 không đủ chứng minh đường CAN sạch lỗi.

**Kết luận giới hạn:** lỗi không nằm ở việc QML xóa/đọc buffer trong các đoạn đo.
SPI 10 MHz đã qua loopback với dữ liệu biết trước và giảm xuống 1 MHz không hết
hụt frame. Có bằng chứng mới về lỗi nhận bản tin CAN tại MCP2515. Chưa đủ dữ liệu
để quy mọi khoảng hụt 021 cho nhiễu SPI hoặc cho riêng NART của ECM.
Thua phân xử đúng chuẩn tự nó không chứng minh có lỗi bản tin CAN; không dùng
MERRF để kết luận đã thua phân xử 020–021.

Firmware tham chiếu ECM/ADAS vẫn `AutoRetransmission = DISABLE`. Đây có thể làm
một lần thua phân xử/lỗi truyền thành frame bị bỏ, nhưng phiên này không đọc được
TXOK/ALST/TERR/TEC/REC trên ECM nên chưa chứng minh tỷ lệ đóng góp của nó.
Cần bổ sung counter kết quả truyền, phân theo ID/mailbox, hoặc một điểm bắt CAN
độc lập để chốt frame mất ở đầu phát hay do khối nhận ngoài chip.
Không bật lại retransmission một cách suy đoán cho lệnh điều khiển motor: nếu đổi
cần giữ giới hạn tuổi/khả năng hủy các lệnh cũ.

Một điểm phần cứng cần xác minh sau là mức RXD từ TJA1050 cấp 5 V sang RXCAN của
MCP2515 cấp 3,3 V theo mô tả đấu nguồn. Giới hạn đầu vào RXCAN là VDD+1 V
([bảng 13-1](https://www.microchip.com/content/dam/mchp/documents/APID/ProductDocuments/DataSheets/MCP2515-Family-Data-Sheet-DS20001801K.pdf#page=74));
cần đo mức thực tế/kiểm tra mạch chuyển mức trên module trước khi coi cách đấu
này là đạt chuẩn. Chưa có phép đo điện áp, termination hoặc dạng sóng nên không
kết luận đây là linh kiện/nguyên nhân đã xác nhận.

Log gốc trên Pi (có thêm bản sao script đã chạy để tái kiểm tra):

- `/home/ras/BasicApp/chan_doan_021_goc_20261211_1`: baseline 60 giây.
- `/home/ras/BasicApp/chan_doan_021_spi_20261211_1`: trace thụ động 30 giây.
- `/home/ras/BasicApp/chan_doan_021_spi_ab_20261211_1`: bốn pha, trace setup và xác nhận khôi phục.
- `/home/ras/BasicApp/chan_doan_021_loopback_20261211_1`: 1.000 frame biết trước, SPI trace và kết quả.

Công cụ ghi thụ động mới không đổi clock/mode CAN; cần root để dùng tracefs:

```sh
sudo python3 cong_cu/ghi_spi_can.py --seconds 30 --output /tmp/trace-can-moi
python3 cong_cu/phan_tich_khoang_hut_can.py /tmp/trace-can-moi/frames.jsonl \
  --spi /tmp/trace-can-moi/spi.txt
python3 tests/kiem_thu_phan_tich_can.py
```

## Buffer CAN và tải CPU

Luồng xử lý: SocketCAN → thread nhận/decoder/trung vị/timeout → buffer snapshot
mới nhất → GUI mỗi 33 ms → Qt Quick/OpenGL ES/GPU.

Buffer `CanSnapshotBuffer` chỉ giữ một bản sao trạng thái và số phiên bản. Dữ liệu
mới thay bản cũ; không có queue không giới hạn hay queued signal cho từng frame.
GUI bỏ qua bản không đổi và chỉ phát notifier khi thuộc tính hiển thị thay đổi.
Các mẫu thô vẫn đi qua bộ lọc trung vị trong thread nhận trước khi ghi snapshot;
GUI không lọc lần hai. Toàn bộ snapshot được gán trước notifier đầu tiên.
Hai nguồn phanh 010/011 được OR sau khi gán cả hai để tránh nháy nhả phanh khi
đổi nguồn. Đây là buffer trạng thái hiển thị, không phải bộ ghi lịch sử sự kiện.

Timeout vẫn tính trong thread nhận ngay cả khi GUI bận. GUI sẽ nhận trạng thái
hết hạn ở lượt cập nhật tiếp theo. Độ trễ thêm do nhịp publish thường 0–33 ms;
Qt có thể trễ hơn nếu hệ điều hành/driver quá tải. Khi tắt ứng dụng, thread nhận
thoát và được join trước khi buffer bị hủy. QML chỉ đọc model thuộc GUI thread.

EGLFS mặc định dùng `QSG_RENDER_LOOP=basic` và swap interval 1 (vsync), tương thích
với đường khởi tạo của bản tham chiếu. `basic` vẫn vẽ bằng OpenGL/GPU; thread nhận
CAN vẫn chạy riêng. Đây là lựa chọn tương thích, không phải kết luận rằng threaded
là nguyên nhân duy nhất của lỗi trên Pi.
Biến `QSG_RENDER_LOOP` được đặt rõ vẫn được tôn trọng. Nhịp publish CAN là 30 Hz,
vạch đường khoảng 60 Hz; đây không phải giới hạn FPS toàn cục.
Nền, đường, xi nhan và vùng cung sáng dùng shader GPU; vạch chia, icon đường nhỏ
và chữ dùng primitive Qt Quick giữ trong scene graph. CPU vẫn cần cho CAN,
JavaScript, tạo glyph chữ và giải mã ảnh lần đầu. Ảnh được chuyển định dạng bằng
hàm Qt tối ưu, thay vòng lặp đọc từng pixel. Không chuyển tác vụ CAN sang GPU.

Trước khi nạp CAN/QML, ứng dụng tạo context OpenGL ES và surface offscreen để
kiểm tra GPU sớm. Platform thực từ `QGuiApplication::platformName()` được dùng
để kiểm tra cả trường hợp EGLFS là mặc định, không có tham số `-platform`.
Ứng dụng log `GL_VENDOR`, `GL_RENDERER`, `GL_VERSION` ở preflight và kiểm tra lại
context render thật của cửa sổ. Nếu không tạo được context/surface, ứng dụng dừng
với lỗi rõ ràng trước khi nạp giao diện; cần kiểm tra bộ EGLFS/Mesa/KMS trên Pi.
Trên Pi cần renderer GPU phù hợp, ví dụ V3D/VC4. Nếu EGLFS dùng llvmpipe,
softpipe, SwiftShader hoặc renderer CPU khác, ứng dụng báo lỗi và thoát thay vì
âm thầm chạy đầy các lõi CPU. Cờ OpenGL không tự biến renderer CPU thành GPU;
cần bộ Mesa/KMS/EGLFS đúng trên Pi. `ECU_ALLOW_SOFTWARE_GL=1` chỉ dành cho chẩn đoán.
Commit tham chiếu `8608325` chỉ thay file kiểm thử, không thay cấu hình render.

Bản mới in `Cluster build: bundled-images-v4` để nhận biết executable đã được deploy.
Các mốc `Startup GPU preflight complete`, `Startup QML loaded`,
`Startup first frame swapped` có thời gian để định vị nếu khởi tạo bị kẹt.
Log cũ chỉ tới `Animation Driver` chưa đủ xác nhận context GPU đã khởi tạo.

## Chạy trên Raspberry Pi

Build lại `BasicApp.pro` bằng Qt 5.15 kit của Pi sau khi cập nhật mã nguồn.
Chọn cấu hình Release, chạy lại qmake, clean/rebuild và deploy executable;
các thay đổi QML được đóng trong qrc. Tắt executable cũ trước khi mở bản mới.

Để kiểm tra renderer (tắt bản ứng dụng đang chạy trước khi mở bản này):

```sh
env -u LIBGL_ALWAYS_SOFTWARE -u QT_QUICK_BACKEND -u QSG_RENDER_LOOP \
  QSG_INFO=1 QT_LOGGING_RULES='qt.scenegraph.general=true' \
  /home/ras/BasicApp/bin/BasicApp -platform eglfs
```

Đối chiếu dòng `Dashboard GL_RENDERER` và log render loop. Không đặt
`MESA_LOADER_DRIVER_OVERRIDE` tùy tiện: tên driver phụ thuộc phần cứng/bộ Mesa.
Đo tải ứng dụng khi có RPM/cảnh báo bằng `top -H -p $(pgrep -n -x BasicApp)`.
Chưa có số đo CPU/FPS trên Pi cho bản sửa này; kiểm thử host không thay thế đo
trên GPU Pi. Cấu hình IRQ affinity của hệ thống không bị thay đổi bởi ứng dụng.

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
Watchdog trong thread nhan kiem tra moi 100 ms: neu khong co callback nhan
trong it nhat 100 ms thi thu doc nonblocking toi da 32 frame tu socket.
Neu ca doc du phong cung khong co du lieu trong 2 giay thi dong/mo lai
socket doc. Co che nay khong down/up can0, khong doi bitrate/listen-only,
khong phat frame. Khi nhan binh thuong moi 50 ms, watchdog khong can doc.

## Loi chan INT da xac minh tren Pi ngay 11/12/2026

Ket noi thuc te: MCP2515 INT o chan vat ly 18 (BCM24), nhung
`/boot/firmware/config.txt` dang dung
`dtoverlay=mcp2515-can0,oscillator=8000000,interrupt=25`.
Device tree dang chay cung chi IRQ level-low tai BCM25 (cells `25 8`).

| Chan vat ly tren header Pi 4 | Ten BCM | Y nghia trong phien debug |
| --- | --- | --- |
| 15 | GPIO22 | Khong phai chan vat ly 18 |
| 18 | GPIO24 | Noi INT ban dau |
| 22 | GPIO25 | Chan overlay dang yeu cau; nguoi dung chon chuyen INT den day |

Bang chung truoc khi sua day: GPIO25 input/pull-down luon low; bo dem IRQ
spi0.0 vuot 73 trieu trong khi RX chi khoang 43 nghin packet; thread
`irq/59-spi0.0` gan 100% CPU, con BasicApp va CAN receive khoang 0.3%/0.1%.
Day la bao ngat o duong driver/GPIO, khong phai UI tu quyet dinh tach khoi CAN.

Phep thu A/B khong reset can0: doi GPIO25 sang pull-up lam chan hi, IRQ
dung va candump dung; tra pull-down thi IRQ tang lien tuc va frame lai
duoc doc. Khi GPIO25 pull-up (driver khong doc), GPIO24 low ke ca khi bat
pull-up; khi driver doc het buffer, GPIO24 hi. Ket qua nay xac nhan tin hieu
INT thuc nam o GPIO24, trong khi kernel dang nghe GPIO25. Cac pull da duoc
tra ve trang thai ban dau sau khi do.

Nguoi dung da chon chuyen day INT sang chan vat ly 22/BCM25. Giu overlay
interrupt=25; khong doi dong thoi ca day va overlay. Neu can giu day o chan
vat ly 18 thi phuong an khac la interrupt=24 va reboot de ap dung.
Sau khi sua, IRQ phai tang theo luu luong frame thay vi hang chuc nghin lan
moi giay. Khi nghe dung INT, mo lai socket khong con la cach thay the cho
viec xu ly ngat phan cung.

Ngoai ra, luc SSH vao Pi, `ip -details` chua co co LISTEN-ONLY va
`cau_hinh_can0.service` chua duoc cai. Da cai va enable/start service nay;
da xac nhan `can <LISTEN-ONLY>` va service enabled/active tren Pi.
Thay doi nay tach biet voi loi chan INT; bat listen-only mot minh khong
sua duoc IRQ dang noi sai GPIO.

### Do sau khi chuyen INT va reboot

Da do truc tiep 300.07 giay voi BasicApp dang chay va mot bo nhan doc lap:

| Chi so | Ket qua |
| --- | --- |
| Mode sau reboot | LISTEN-ONLY, ERROR-ACTIVE; service tu active |
| RX packets tang | 31,068 |
| IRQ spi0.0 tang | 31,056; khong con bao ngat hang chuc nghin lan/giay |
| RX errors/dropped/overrun tang trong lan do | 0/0/0 |
| Khoang mat toan bo data doc lap >=2 giay | Khong ghi nhan |
| CPU thread IRQ sau sua day | Khoang 0.6%, truoc do gan 100% |
| Tuoi queue theo timestamp kernel | 0.023..70.406 ms |

KHONG the ket luan tat ca da on: 021 van co gap toi 1,499.89 ms, 051 toi
3,503.22 ms va 070 toi 11,599.69 ms, vuot gioi han freshness cua Cluster.
Capture co ID ngoai giao thuc 1888e1e nhu 000/100/110/510 va mau 050#21,
050#CC khong hop le. Da doi chieu bang candump goc: trong 2,000 frame
kiem tra tiep theo cung thay 100#00, nen khong chi la loi parser Python.
051 co ca CC ACTIVE va AEB BRAKING/RECOVERY/FAULT trong lan do; chua ghi
nhan ACC ACTIVE. Cac mau FAULT ly do SPEED TIMEOUT/PEDAL TIMEOUT la du lieu
do ADAS phat, khac voi dong ADAS OFFLINE do Cluster tu danh dau het han.

Loi INT da duoc sua va da het bao ngat, nhung tinh toan ven/chu ky tung ID
van can dieu tra tiep. So dem loi bang 0 o listen-only khong chung minh
duong CAN khong nhieu (error counters cua MCP2515 bi deactivate trong mode
nay); SPI transaction errors=0 cung khong kiem chung tung bit da doc dung.
Chua phan biet duoc loi doc SPI, tin hieu tren bus hay frame tu node phat.

SPI hien van 10 MHz theo device tree. Da de xuat A/B 1 MHz, nhung nguoi
dung chon CHUA reboot/CHUA thay doi cau hinh, nen khong thuc hien.
Nguoi dung cho biet MCP2515 cap 3.3 V, IC transceiver da tach nguon cap
5 V, day SPI khoang 10 cm. Can xac nhan ma IC va muc logic RXD/TXD thuc
truoc khi ket luan do cach tach nguon. Khong tu doi sample-point, firmware
motor hoac tat listen-only de thu nghiem trong phien nay.

Tham chieu: [MCP2515 datasheet, muc 10.3](https://www.microchip.com/content/dam/mchp/documents/APID/ProductDocuments/DataSheets/MCP2515-Family-Data-Sheet-DS20001801K.pdf)
quy dinh listen-only tat phat ACK/error flag va reset/ngung dem error
counters. Vi vay khong the tu man hinh OFFLINE suy ra chip tu bus-off vi
nhieu. [Overlay Raspberry Pi](https://github.com/raspberrypi/linux/blob/rpi-6.6.y/arch/arm/boot/dts/overlays/mcp2515-can0-overlay.dts)
khai bao BCM25, IRQ level-low; can doi chieu voi device tree thuc tren Pi.

## Thu thap bang chung doc lap voi BasicApp

Cong cu `cong_cu/thu_thap_loi_can.py` dung thu vien chuan Python 3 va mo
mot SocketCAN doc lap. Khong phat frame, khong down/up, khong sua pull GPIO,
khong ghi thanh ghi MCP2515 hay thay doi firmware. Chay tren Pi:

```sh
python3 /home/ras/BasicApp/cong_cu/thu_thap_loi_can.py --seconds 600
```

Cong cu in thu muc ket qua. `frames.jsonl` giu moi frame va timestamp
kernel/tuoi frame trong queue (neu kernel ho tro), khong phat lai frame cu.
`timeline.jsonl` ghi RX/errors/drop/IRQ va thread BasicApp moi giay, kem
device tree, pin INT, trang thai listen-only, kernel log, throttling o dau,
khi mat data doc lap >=2 giay va luc ket thuc. Sau 15 giay mat data lien tuc
se chot log; cung co the Ctrl+C ngay luc UI bi loi. Khong reset interface
truoc khi chot bang chung. Dmesg co the bi gioi han quyen; loi quyen cung
duoc giu trong ket qua, khong bi thay bang thong tin trong.

`probe_socket_drops` la drop cua cong cu, khong phai drop cua socket BasicApp.
Timestamp kernel thuoc clock realtime; tuoi queue am/nhay co the do doi gio
he thong, can doi chieu mono_ns. Nhip hien thi 30/60 FPS khong quy dinh toc
do SPI hoac chan IRQ. Neu ca socket doc lap ngung nhan, can dieu tra duong
CAN/SPI/IRQ truoc QML.

```sh
python3 tests/kiem_thu_thu_thap_can.py
```

## ADAS OFFLINE va dong ho hien dau —

`ADAS OFFLINE` la trang thai Cluster khong co mau `051` hop le con hieu luc;
khong phai thong diep khang dinh ECU ADAS da hong. Khong nhan mau hop le trong
500 ms se xoa trang thai ADAS. Mat mau `021` hop le qua 350 ms se hien `—` tren
hai dong ho; mat mau nhien lieu/nuoc lam mat trong `070` qua 2500 ms se an
gia tri va tam chay. Mat socket se xoa cac nhom ngay. Khi co mau hop le tro
lai, cac nhom tu phuc hoi; khong can khoi dong lai Cluster.

Khi tat ca cung mat, can phan biet bus/node ngung phat, MCP2515/SPI/IRQ khong
con nhan, socket disconnect, va frame van den nhung bi decoder tu choi.
Listen-only khong dam bao khong co loi duong truyen; Pi cung khong the giup
ACK hoac khoi dong lai CAN cua cac STM32 trong mode nay.

Trace nguoi dung gui khi OFFLINE van co `021#094E` (90 RPM, 78 km/h),
`051#0400000100000000` (AEB READY) va `070#001C3A0600404007` (0% xang,
28 do C). Tat ca duoc decoder chap nhan trong test replay. Trace nay cho
thay duong driver-to-candump van co du lieu tai thoi diem ghi; chua co bang
chung ket luan nhieu hay mat toan bus. Ban cu chi reconnect khi socket tra
loi, nen socket van mo nhung ngung thong bao/nhan co the de UI OFFLINE vo han.
Doc du phong va reconnect khi im lang bo sung duong phuc hoi cho truong hop
do. Day la co che phuc hoi, khong phai ket luan nguyen nhan goc. Dieu tra
truc tiep ngay 11/12 o tren da phat hien lech chan INT va bao ngat.

Bo nhan ghi `CAN data expired` mot lan moi khi mot nhom het han, kem ID,
gioi han, tuoi frame nhan/giai ma cuoi, tong received/rejected va DLC/payload
cuoi. `last_subscribed_data_ms_ago` chi tinh 8 ID Cluster dang dang ky nhan,
khong phai tat ca luu luong tren bus. Voi 070, frame co the duoc chap nhan
mot phan (vi du nuoc lam mat hop le, nhien lieu FF), nen can xem ca payload.
Thong bao `CAN controller error` chi in toi da mot lan/giay, kem flags,
bus_off, restarted va dem error_frames do driver cung cap. Dang ky thong bao
loi nay chi la nhan qua SocketCAN, khong thay doi listen-only va khong phat.
`CAN backup read recovered queued data` cho biet doc du phong da lay duoc
frame sau mot khoang trong; `reopening receive socket` cho biet da chu dong
mo lai socket im lang. Nhanh phuc hoi nay khong sua duoc node phat bi treo
hoac loi driver phan cung toan interface.
Khong phai driver nao cung bao du moi loi, nen khong co log loi khong loai
tru duoc su co phan cung.

Ngay khi man hinh bi nhu hinh, chay tren Pi (giu Cluster dang chay):

```sh
ip -details -statistics link show can0
timeout 15 candump -t a -e -d can0
ip -details -statistics link show can0
```

`ERROR-ACTIVE` la ten trang thai CAN binh thuong, khong tu no chi ra loi.
So sanh RX packets, dropped, overrun, bus-errors va trang thai truoc/sau.
Neu candump cung ngung, loi nam truoc decoder/QML; can kiem tra bus, node
phat va bo nhan Pi. Neu candump van co 021/051/070, doi chieu DLC/payload
voi log timeout/rejected. Can giu lai log truoc va sau khi bam CC/ACC de
tim quan he nhan qua; chi anh chup chua du ket luan la nhieu.

Trong firmware CAN tham chieu 1888e1e, ECM dat `AutoBusOff = DISABLE`,
con ADAS/BCM bat tu phuc hoi. Neu ECM that su roi vao bus-off thi co the
ngung phat 021/070 den khi phuc hoi thu cong/reset. Day la mot huong can
xac minh bang CAN ESR/TEC/REC tren ECM, chua phai nguyen nhan da do duoc
tren mo hinh. Khong tu dong doi firmware motor dua tren anh chup Cluster.

## Hieu chinh hai phia diem mu

Giai ma 030 van theo giao thuc: cap byte 0/1, 2/3, 4/5 lan luot la
trai, truoc, phai. Lop hien thi dao hai canh bao ben theo phan hoi mo hinh
nguoi dung bi nguoc trai/phai; canh bao truoc va xi nhan khong bi dao.
Co the ve dung thu tu byte giao thuc sau khi doi vi tri cam bien bang:

```sh
ECU_SWAP_BLIND_SIDES=0 /home/ras/BasicApp/bin/BasicApp -platform eglfs
```

Mac dinh ECU_SWAP_BLIND_SIDES khong dat (hoac khac 0) thi dao hai ben.
Chi doi anh huong canh bao diem mu, khong thay doi du lieu phanh/CC/ACC.

## Frame mẫu để thử trên mô hình

| Frame hex | Kết quả |
| --- | --- |
| `010#01`, sau đó `011#00` | Hai đèn phanh sáng trong thời gian nguồn ADAS còn hiệu lực. |
| `010#00`, `011#01` | Hai đèn phanh sáng theo ECM. Gửi `011#00` để tắt. |
| `021#1532` | 210 RPM, 50 km/h. Vạch đường chạy. |
| `021#3278` | 500 RPM, 120 km/h. |
| `021#64F0` | 1000 RPM, 240 km/h. Gửi `021#0000` để dừng vạch. |
| `030#0328020F0105` | Nháy cả hai bên (40 cm trái, 5 cm phải) và icon phía trước (15 cm). |
| `030#003C020FFFFF` | Chỉ cảnh báo phía trước ở 15 cm. |
| `060#01`, `060#04`, `060#07`, `060#00` | Trái, phải, hazard cùng pha, tắt. |
| `070#3E508006003C4107` | 62% nhiên liệu, 80 °C nước làm mát, tầm chạy khoảng 399 km. |
| `070#FF508006003C4107` lặp | Nhiệt độ cập nhật. Tầm chạy hiện `—` sau 2,5 s kể từ mẫu xăng hợp lệ cuối. |
| `050#06` rồi `051#0402000101323200` | Yêu cầu CC rồi CC ACTIVE. |
| `051#0400010520000006` (050 không có) | ACC chữ mờ: standby, lý do FRONT SENSOR chỉ giữ trong model. |
| `051#040000052002000E` | Lỗi khởi động ADAS, chữ mờ; lỗi 2 chỉ giữ trong payload/log. |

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

Kiểm thử buffer bằng Qt Core thật: một producer ghi 100.000 snapshot trong khi
consumer đọc; kiểm tra bản sao nhất quán, bản mới nhất thắng khi GUI chậm và
không phát lại hàng đợi cũ. Chạy từ thư mục `BasicApp` trên Linux:

```sh
g++ -std=c++11 -fPIC -pthread $(pkg-config --cflags Qt5Core) \
  tests/kiem_thu_bo_dem_can.cpp -o /tmp/kiem_thu_buffer \
  $(pkg-config --libs Qt5Core)
/tmp/kiem_thu_buffer
```

Kiem thu timeout/recovery tren host, dung socketpair UNIX gia lap (khong
phat frame CAN len phan cung):

```sh
moc ma_nguon/du_lieu_cum_dong_ho.h -o /tmp/moc_timeout_model.cpp
moc ma_nguon/nguon_du_lieu_can.h -o /tmp/moc_timeout_source.cpp
g++ -std=c++11 -fPIC -pthread -Ima_nguon $(pkg-config --cflags Qt5Core) \
  tests/kiem_thu_timeout_can.cpp ma_nguon/giai_ma_can.cpp \
  ma_nguon/du_lieu_cum_dong_ho.cpp /tmp/moc_timeout_model.cpp \
  /tmp/moc_timeout_source.cpp -o /tmp/kiem_thu_timeout_can $(pkg-config --libs Qt5Core)
/tmp/kiem_thu_timeout_can
```

Kiểm thử logic QML (ưu tiên/debounce/giữ nhãn, ODO và vạch đường x2), không
mở cửa sổ và không dùng CAN thật:

```sh
g++ -std=c++11 -fPIC $(pkg-config --cflags Qt5Gui Qt5Qml) \
  tests/kiem_thu_hien_thi.cpp -o /tmp/kiem_thu_hien_thi \
  $(pkg-config --libs Qt5Gui Qt5Qml)
QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software /tmp/kiem_thu_hien_thi .
```

Kiểm thử model/snapshot và buffer đã chạy với Qt Core 5.15.2 thật trên host;
shader đã compile/link và kiểm tra pixel qua OpenGL. Các kiểm thử này chưa phải
đo hiệu năng hay kiểm thử SocketCAN trên Pi. Model/snapshot giữ đầy đủ các kiểm
tra ngưỡng và giao thức trước đây.
