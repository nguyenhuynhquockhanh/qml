# Lan ngat CAN 18:10 ngay 11/12/2026

Gio UTC+7. Day la lan loi moi, can tach khoi lan MCP2515 ve Configuration
da ghi trong `CHAN_DOAN_MAT_CAN_20261211.md`.

## Trang thai bat duoc truoc khi khoi phuc

Luc 18:12:27, BasicApp PID 4688 van song, CPU trung binh 4,7% sau 207 giay.
Interface van co co IFF_UP va cau hinh Listen-only 125 kbit/s, nhung kernel
bao BUS-OFF, NO-CARRIER, operstate DOWN, restart-ms=0. Bo dem bus-off=3,
error-warning=4, error-passive=4. RX=968738, TX packets=0. GPIO25 cao,
vcgencmd get_throttled=0x0. Bo nhan SocketCAN doc lap cung khong co data moi.

SHA256 binary dang chay la
`e0337a6921248826a0172115db3dd36d116a2367706c6ef653d129b9ab5ca79b`,
khop binary build tu commit `d63f507`, co du hai bo loc EMA phu. Luong CAN
van cho poll; khong thay busy-loop cua GUI/bo loc trong anh chup luong.

Kernel journal co ba lan BUS-OFF: 16:47:28, 17:55:35 va 18:10:21.
Commit them EMA nhien lieu/nhiet do la `d63f507` luc 17:24:22.
Vi vay BUS-OFF da xuat hien truoc khi them hai bo loc. Moc thoi gian nay
khong tu loai tru mot tac dong gian tiep cua tai/nguon o cac lan sau.

Da doc ba mau thanh ghi luc 18:14:50 bang cong cu chi READ da duoc cho phep,
go module ngay sau khi doc. Ket qua ba mau giong nhau:

| Thanh ghi | Gia tri |
| --- | --- |
| CANSTAT / CANCTRL | 20 / 60 |
| TEC / REC | 00 / 00 |
| CNF3 / CNF2 / CNF1 | 01 / B5 / 01 |
| CANINTE / CANINTF / EFLG | 3F / 80 / 00 |
| TXB0/1/2CTRL | 00 / 00 / 00 |
| RXB0/1CTRL | 66 / 60 |

CANSTAT bao Sleep, trong khi REQOP cua CANCTRL bao Listen-only. Timing va
interrupt van con, khong giong mau reset-default 80/87 va CNF=0 truoc do.
Day la anh chup SAU khi driver da xu ly BUS-OFF; khong dung EFLG/TEC=0 o
thoi diem nay de tu dong ket luan BUS-OFF gia hay loai tru loi SPI.

Driver mcp251x phan loai BUS-OFF neu bit EFLG.TXBO duoc doc la 1; voi
restart-ms=0 no dung nhan va yeu cau chip vao Sleep. Dieu nay giai thich
vi sao mo lai socket trong app khong cuu duoc interface. Chua bat duoc
giao dich SPI/cac co ngay truoc lan BUS-OFF 18:10 nen chua chot tac nhan.
[Ma nguon doi chieu Linux v6.18](https://github.com/torvalds/linux/blob/v6.18/drivers/net/can/spi/mcp251x.c#L1069).

## Luot doi chung thu nhat

Giu nguyen binary va PID 4688, ca hai EMA phu van bat. Sau khi luu bang chung,
chi down/up can0, khong doi SPI 10 MHz, 125 kbit/s hay Listen-only.
Theo doi khoang 175 giay trong luc nguoi dung thoc/nha ga:

- 19029 frame SocketCAN la prefix khop 19031 lan READ_RX_BUFFER; hai giao dich
  cuoi nam o bien dong socket.
- 1995 frame 021, RPM 0..220, km/h 0..192, 488 lan thay doi gia tri speed.
- EFLG=00 o ca 57089 lan doc trang thai. Khong co error frame moi.
- RX/errors/drop/overrun khong co loi moi, TX van 0; trace overrun=0 tren bon CPU.
- Bo dem BUS-OFF van 3; interface ve ERROR-ACTIVE, ung dung tiep tuc nhan.
- Trace chi thay lenh ghi mode/timing thuoc lan down/up doi chung da danh dau;
  khong thay lenh SPI RESET C0.

Luot nay khong tai hien ngat ngay voi hai EMA dang bat. No khong chung minh
he thong se khong loi nua, cung chua xac dinh nguyen nhan dien/SPI cua BUS-OFF.
CPU app trung binh theo delta CPU-time cua tung thread la 28,5% mot loi.

## Luot thu lai theo yeu cau nguoi dung

Giu nguyen binary/PID, khong down/up them, khong sua frontend. Ghi them 295,23
giay trong luc nguoi dung tiep tuc thao tac ga:

- 31536 frame SocketCAN khop prefix 31537 lan READ_RX_BUFFER; mot giao dich
  cuoi nam o bien ket thuc bo nhan.
- 3299 frame 021: RPM 40..210, km/h 33..190, 1139 lan doi gia tri speed.
- 94531 lan doc EFLG deu 00, khong co TXBO hay error frame trong trace.
- Khong co lenh LOAD_TX_BUFFER/RTS tu host, TX packets van 0.
- Khong co rx_errors/drop/overrun moi; trace overrun=0 tren bon CPU.
- CPU app trung binh 29,9% mot loi; bo dem BUS-OFF van 3, ERROR-ACTIVE.

Hai luot ghi gan 8 phut co tong 50565 frame va 1627 lan doi speed, khong tai
hien BUS-OFF moi. Ket qua khong ung ho ket luan hai EMA phu truc tiep gay
ngat ngay/bao CPU. Chua bat duoc co EFLG/SPI ngay luc BUS-OFF 18:10:21,
nen chua the chot loi vat ly, ghi/doc SPI sai hay van de khac tai controller.
Khong suy ra TEC/EFLG doc sau su co bang 0 nghia la driver bao sai.
Khong thay doi/got bo EMA, khong bat auto-restart de che su co.

Log goc tren Pi:
`/home/ras/BasicApp/bang_chung_busoff_20261211-181419/`.
Co baseline, binary hash, kernel journal, snapshot thanh ghi, bo nhan doc lap,
trace SPI/CAN, control_actions.json va analysis_live.json.
Luot thu lai o `repeat/`; `summary.json`, `analysis_live_final.json` va
`analysis_repeat_final.json` chot thong ke hai luot.
Ban sao log goc da tai ve may phat trien tai
`/tmp/bang_chung_busoff_181419.tar.gz` (khong dua raw trace vao Git).
ERROR-ACTIVE la trang thai xac nhan luc ket thuc hai luot; ket noi SSH
kiem tra bo sung sau khi tai log bi timeout, khong dung timeout SSH de
suy ra CAN da BUS-OFF them.

Bo phan tich trace duoc bo sung moc doc EFLG.TXBO va lenh LOAD_TX_BUFFER/RTS
de phan biet co driver doc va lenh truyen do host gui. Co latched khong phai
bo dem su kien doc lap; trace byte du kien khong chung minh muc dien tren day.
Khong sua code CAN, khong them auto-restart de che loi va khong go EMA theo
suy doan khi chua co bang chung ve quan he nhan qua.
