# Doc thanh ghi MCP2515 khi dang loi

Cong cu chan doan tuy chon, khong duoc build/install/nap boi BasicApp.
Can kernel headers dung phien ban Pi. Chi nap sau khi da xem source va chap
nhan viec chay ma chan doan trong kernel. Module loi van co the lam Pi treo;
khong nap tren he thong dang dieu khien xe that.
Linux danh dau kernel da nap module ngoai cay ma (tainted); dau nay con toi
lan reboot tiep theo du da go module. Khong tu reboot de xoa dau chan doan.

Module chi gui lenh SPI READ `03`, tren `spi0.0` da bind voi `mcp251x`.
SPI core serialize tung giao dich voi driver. Khong thay chip select thu cong,
khong doi clock, khong unbind, ghi thanh ghi, reset, doc RX buffer hay phat CAN.
Doc ba mau CANSTAT/CANCTRL, TEC/REC, CNF3..EFLG, TXBnCTRL va RXBnCTRL.
Khong doc bo dem nhan, khong xoa CANINTF. Khong tao thread hoac timer nen.

```sh
make
sudo insmod ./doc_thanh_ghi_mcp2515.ko
sudo dmesg | tail -35
sudo rmmod doc_thanh_ghi_mcp2515
```

Can giu log truoc khi down/up can0. CANSTAT[7:5] moi la mode thuc cua chip;
`ip -details` hien cau hinh driver, khong bao dam chip van o mode do sau loi.
OPMODE `011` = listen-only, `100` = configuration; can doi chieu CNF va CANINTE
voi mau dang chay binh thuong. Tat ca byte `00`/`FF` khong tu chung minh mode:
can kiem tra nhieu mau va giao dich SPI thanh cong.
