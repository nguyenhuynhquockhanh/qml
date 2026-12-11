# Cau truc du an cluster

`main.cpp` khoi tao Qt, ket noi model voi QML va nap giao dien. `main.qml`
giu cua so 1024x600, ti le hien thi va cac gia tri dua vao giao dien.

| Thu muc/file | Chuc nang |
| --- | --- |
| `ma_nguon/cau_hinh_do_hoa.*` | EGLFS KMS/OpenGL ES/basic+vsync; preflight GPU sau QGuiApplication va truoc CAN/QML, kiem tra lai context cua so. |
| `ma_nguon/nha_cung_cap_anh.*` | Doc pixel premultiplied da chuan bi, tu dung ban nhung trong binary neu file ngoai thieu/hong; nap bat dong bo va cache. |
| `cong_cu/chuan_bi_anh.cpp` | Cong cu desktop tao anh `.argb` tu PNG; xem `TOI_UU_NAP_ANH.md`. |
| `cong_cu/thu_thap_loi_can.py` | Bo nhan doc lap chi doc, ghi timestamp kernel, RX/errors/IRQ va trang thai driver de dieu tra mat CAN tren Pi. |
| `cong_cu/ghi_spi_can.py`, `cong_cu/phan_tich_khoang_hut_can.py` | Ghi trace SPI0.0 dong thoi voi CAN0 va doi chieu byte/thu tu, thong ke khoang hut theo ID; khong phat CAN hay doi clock. |
| `ma_nguon/nguon_du_lieu_can.*` | Thread CAN receive so huu socket, QSocketNotifier, decoder, model nhan va timer timeout/reconnect. GUI lay snapshot moi nhat moi 33 ms. |
| `ma_nguon/bo_dem_can.h` | Buffer mot snapshot co dinh, mutex bao ve ban sao; ghi de du lieu cu, khong xep hang signal theo tung frame. |
| `ma_nguon/giai_ma_can.*` | Giai ma phanh `0x010/011`, RPM va km/h `0x021`, sonar `0x030`, yeu cau/trang thai ADAS `0x050/051`, xi nhan `0x060` va nhien lieu/nuoc lam mat `0x070`. |
| `ma_nguon/du_lieu_cum_dong_ho.*` | Gia tri va tin hieu thay doi cho QML. |
| `qml/Giao_dien_cum_dong_ho.qml` | Ghep cac lop giao dien theo thu tu `z`. |
| `qml/Cum_hai_dong_ho.qml`, `qml/Dong_ho.qml` | Vi tri dong ho, vach chia Rectangle va chu Text.QtRendering; khong Canvas. |
| `qml/Gia_tri_hien_thi_muot.qml` | Loc EMA moi 16 ms: speed/nhien lieu/nhiet do nuoc 95/5, RPM 90/10. Trong so tung dong ho o `Cum_hai_dong_ho.qml`; khong thay du lieu CAN/ODO. |
| `cong_cu/doc_thanh_ghi_mcp2515/` | Module kernel chan doan tuy chon, chi SPI READ thong qua SPI core; khong duoc nap tu dong hay lien ket vao BasicApp. |
| `qml/Vung_sang_cung.qml` | ShaderEffect OpenGL ES ve dai sang tren mesh co dinh; thay doi gia tri bang uniform, khong dung PathAngleArc dong. |
| `qml/Nen_cum_dong_ho.qml`, `qml/Vien_cum_dong_ho.qml` | Nen radial shader GPU va khung anh texture. |
| `qml/Canh_duong.qml`, `qml/Xe_trung_bay.qml` | Duong phoi canh shader GPU, vach chay Rectangle va anh xe texture. |
| `qml/Thong_tin_phia_tren.qml`, `qml/Thong_tin_hanh_trinh.qml` | Gio, ngay, trang thai CC/ACC/AEB, tam chay va ODO. |
| `qml/Che_do_hien_thi.qml` | Chon nhan CC/ACC/AEB, uu tien phanh khan cap, debounce va giu nhan qua khoang hut ngan. Khong dieu khien motor. |
| `qml/Quang_duong_mo_phong.qml` | Tich phan km/h theo thoi gian cho ODO; dung khi du lieu chuyen dong cu/xe dung, reset khi mo app. |
| `qml/Den_tin_hieu.qml`, `qml/Xi_nhan.qml`, `qml/Canh_bao_nhap_nhay.qml`, `qml/Cum_bieu_tuong_canh_bao.qml` | Xi nhan, diem mu va cac icon canh bao. |
| `images/`, `fonts/` | Tai nguyen dang su dung; `images.qrc` nhung ca PNG goc va pixel da chuan bi de binary luon co du anh tren Pi. |

`qmlscene main.qml` dung anh tu `images/` tren may phat trien. Ban Pi dung
`image://dashboard/` va thu muc `/home/ras/BasicApp/bin/images` de giu cach nap
anh da chuan bi. File ngoai `images/da_chuan_bi` la tuy chon; binary tu co ban
anh nhung du phong. Danh sach QML trong `qml.qrc` giu cung cau truc duong dan voi
file tren dia. `BasicApp.pro` khai bao cac file C++ va anh can cai len Pi.

Giao thuc CAN va cach cau hinh `can0` duoc mo ta trong `CAN_INPUT.md`.
