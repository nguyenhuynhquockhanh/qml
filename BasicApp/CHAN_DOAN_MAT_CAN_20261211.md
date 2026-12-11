# MCP2515 mat cau hinh khi cluster ngung nhan

Do tren Pi ngay 11/12/2026, gio UTC+7. Ban dang loi la `smooth-gauges-v7`,
commit `24fdd17`, PID 1816. Nguoi dung xac nhan cac node khac van hoat dong.

## Bang chung truoc khi khoi tao lai

- Socket CAN doc lap, khong filter ID, nhan 0 frame trong 12 giay.
- Tam dung toan bo BasicApp bang SIGSTOP, do them 12 giay, van 0 frame;
  sau do SIGCONT de tra app ve binh thuong. Khong down/up o hai pha nay.
- RX giu nguyen 413142, IRQ59 cua SPI0.0 khong tang. GPIO25 o muc cao,
  `/proc/irq/59/spurious` co count=0, unhandled=0. Khong phai bao ngat o lan nay.
- `ip` van bao UP, LISTEN-ONLY, ERROR-ACTIVE, 125000 bit/s; counters khong tang.
  Thread CAN receive van cho poll, watchdog van chay va mo lai socket moi ~2 giay.
- `vcgencmd get_throttled` = 0x0. Dieu nay khong do duoc nguon ngay chan MCP2515.

Sau khi duoc nguoi dung cho phep, doc ba mau thanh ghi qua SPI core luc
16:29:23; khong unbind, reset, ghi thanh ghi hay doc bo dem RX. Ca ba mau giong nhau.
Module chi doc da duoc go ngay sau phep do.

| Thanh ghi | Luc mat CAN | Sau khoi tao lai, 16:30:41 |
| --- | --- | --- |
| CANSTAT (0E) | 80 | 60 |
| CANCTRL (0F) | 87 | 60 |
| TEC, REC (1C..1D) | 00 00 | 00 00 |
| CNF3, CNF2, CNF1 (28..2A) | 00 00 00 | 01 B5 01 |
| CANINTE (2B) | 00 | 3F |
| CANINTF, EFLG (2C..2D) | 00 00 | 80 00 |
| RXB0CTRL, RXB1CTRL (60,70) | 00, 00 | 66, 60 |

CANSTAT.OPMODE=100 la Configuration, khong phai Listen-only (011).
CANCTRL=87 va cac thanh ghi timing/interrupt ve 0 phu hop trang thai mac dinh
sau reset. Khi CANINTE=0, chip khong phat ngat RX, giai thich GPIO25 cao va
RX/IRQ ngung tang. Gia tri `ip` la trang thai/cau hinh driver dang giu,
khong chung minh phan cung con o Listen-only.

Nguon doi chieu: [Microchip DS20001801K, muc 9, 10.1 va register 10-1/10-2](https://ww1.microchip.com/downloads/en/DeviceDoc/MCP2515-Family-Data-Sheet-DS20001801K.pdf#page=57).
Khong dung CANINTF.MERRF=80 lam bo dem so loi, va khong quy no rieng cho ID021.

## Doi chung khoi phuc

Giu nguyen binary v7 va PID 1816. Chi down/up can0, giu 125k Listen-only va
SPI 10 MHz, khong reboot Pi, khong sua STM32. Sau 2 giay RX tang len 413325;
CANSTAT/CANCTRL ve 60/60 va timing/interrupt co lai. Chinh app dang chay nhan
lai du lieu, khong can restart GUI. Theo doi tiep 130 giay, RX tiep tuc tang,
khong co khoang dung RX 3 giay trong pha nay.

**Ket luan da xac nhan:** lan dung nhan nay co loi o trang thai MCP2515:
chip da ve Configuration va mat cau hinh. Khong phai chi QML khong doc buffer
hay luong CAN bi animation khoa. Chua chung minh duoc tac nhan gay reset:
nguon sut cuc bo, chan RESET, loi tin hieu SPI hay van de module van can phan biet.
Tam dung GUI sau khi chip da reset khong tu loai tru viec tai/nguon chung co
the gop phan kich loi truoc do.

Phep trace dau tien `live_v7` bi ENETDOWN khi down/up doi chung; khong dung no
de ket luan co/khong lenh SPI RESET. Cong cu ghi da sua de cho interface len lai
va tiep tuc trace. Bo phan tich nay liet ke C0 va cac lenh ghi mode/timing tu host;
khong thay C0 tren trace khong tu loai tru byte bi nhieu tren day.

Trace thu lai `live_v7_v8` trong 120 giay, bao gom lan thay binary v7 sang EMA v8:
12.151 frame SocketCAN la prefix khop chinh xac cua 12.152 lan READ_RX_BUFFER,
mot giao dich SPI cuoi nam o bien dong socket. Kernel RX tang 12.156 (moc lay
counter va mo socket khong trung nhau). Khong co rx_dropped/rx_errors/overrun,
trace overrun=0 tren ca bon CPU, TX khong tang. Khong thay host gui lenh SPI C0
hay ghi mode/timing. Day la bang chung khoi dong lai GUI khong reset MCP2515
trong doan do; **khong phai trace cua su kien reset ban dau**. RPM/km/h trong
doan nay deu 0, nen khong coi la da vuot qua stress thoc ga tren phan cung.
Module doc da go va instance trace da don sau khi ket thuc. V8 van chay V3D.

Log goc giu tren Pi tai:
`/home/ras/BasicApp/bang_chung_mat_can_v7_20261211-162100/`.
Co `app_before.log`, `app_before_reinit.log`, `receiver/`, `app_paused/`,
`mcp_registers_failed.txt`, `mcp_registers_restored.txt` va trace thu lai.
Bao cao trace cuoi: `analysis_v7_v8.json`.

## Thay doi phan hien thi

Ban v8 thay SmoothedAnimation bang EMA trong `qml/Gia_tri_hien_thi_muot.qml`:
90% so cu + 10% dich moi tai nhip 16 ms; he so duoc chuan hoa theo elapsed-time.
Muon muot hon doi `newSampleWeight` tu 0.10 thanh 0.05 (95% cu + 5% moi).
Gia tri giu dang so thuc, so va cung sang dung chung ket qua.
Khong thay decoder, buffer, timeout, ODO hay che do CAN. Doi EMA khong phai
bien phap sua viec MCP2515 mat cau hinh; khong coi la da sua xong loi phan cung.

Can do VDD va RESET ngay tai MCP2515 khi thoc/nha ga de tach nguon/RESET khoi
loi SPI. Kiem tra lai muc RXD TJA1050 cap 5V vao MCP2515 cap 3.3V tren module
da tach nguon; chua co phep do dien ap nen chua ket luan nguyen nhan dien cu the.
Khong cai daemon down/up lap lai de che bang chung.
