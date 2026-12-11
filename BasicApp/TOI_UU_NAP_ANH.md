# Nap anh tren Raspberry Pi

Ban `bundled-images-v4` giu viec bo `convertToFormat()` va `scaled()` khoi
`NhaCungCapAnh::requestImage()`. Qt Quick 5.15
(`qtdeclarative/src/quick/util/qquickpixmapcache.cpp`,
`QQuickDefaultTextureFactory`) tu convert anh neu format khong phai RGB32
hoac ARGB32_Premultiplied. Chi xoa lenh convert trong provider se co the
chuyen cung cong viec do sang ben trong Qt. Async chi doi thread nap anh,
khong lam giam tong cong viec chuyen doi pixel.

Viec chuan bi pixel duoc chuyen sang desktop. `images/da_chuan_bi/*.argb`
duoc commit cung source va nhung khong nen vao `images.qrc`. File gom dong header
ASCII `CLARGB1 <width> <height>\n`, tiep theo la width*height*4 byte BGRA
premultiplied little-endian, khop QImage::Format_ARGB32_Premultiplied tren
Pi aarch64 little-endian. Khong nen mo file nay nhu PNG.

Ban v3 chi doc file ben ngoai binary nen neu Qt Creator chua deploy thu muc
`images/da_chuan_bi`, toan bo icon, xe va khung bi mat. Ban v4 nhung du 16
anh vao executable. Neu file ben ngoai thieu hoac hong, provider tu doc
`:/images/da_chuan_bi/` trong binary. Chi copy executable moi cung du anh.
Tai nguyen pixel nhung khong nen, nen khong phat sinh giai nen PNG hay
premultiply lai tren Pi. Binary tang khoang 8.2 MiB tai nguyen.

Provider doc truc tiep vao QImage, kiem tra kich thuoc/do dai, cache theo
ten file va tra ve ban sao chia se pixel. `requestedSize` khong kich hoat
resize tren Pi: kich thuoc texture duoc chot trong cong cu desktop. GPU
scale theo kich thuoc Item QML. Qt Quick nhan dung format dau vao, tranh
nhanh convert trong texture factory. Day la anh pixel da chuan bi, khong
phai texture nen GPU.

Icon front-proximity goc 1254x1254 duoc chuan bi thanh 128x128; hazard la SVG
tam giac cham than Lucide vien dam render san thanh PNG 128x128, cung mau/padding voi icon phanh.
Du cho Item 22 px (hazard) va 18 px (front) tren man 2.5K. Khung 1774x887, xe 384x576,
icon khac giu kich thuoc goc. PNG goc van phuc vu qmlscene va viec tai tao
tai nguyen. Cache pixel them khoang 8.2 MiB neu nap du 16 anh, ngoai bo nho
texture GPU; doi lai khong can decode va convert lai khi Qt nho tai nguyen.

Tat ca Image nap bat dong bo; source chi phu thuoc ten tai nguyen, khong
phu thuoc toc do/CAN/trang thai nhap nhay. Hien tai chi co mot man cluster,
khong co man phu can dat vao Loader. Dat ca cluster vao Loader active=false
se khien man hinh khong hien thi.

## Tao lai tai nguyen tren Ubuntu

Chay tu thu muc BasicApp, voi Qt5 development packages tren may desktop:

```sh
g++ -std=c++11 -fPIC $(pkg-config --cflags Qt5Gui) \
  cong_cu/chuan_bi_anh.cpp -o /tmp/chuan_bi_anh $(pkg-config --libs Qt5Gui)
/tmp/chuan_bi_anh images
```

Chay lai sau moi lan thay PNG; commit ca PNG va file `.argb` tuong ung.
Neu sua `images/warning-hazard.svg`, render lai PNG tren desktop truoc:

```sh
g++ -std=c++11 -fPIC $(pkg-config --cflags Qt5Gui Qt5Svg) \
  cong_cu/tao_icon_hazard.cpp -o /tmp/tao_icon_hazard $(pkg-config --libs Qt5Gui Qt5Svg)
QT_QPA_PLATFORM=offscreen /tmp/tao_icon_hazard images
/tmp/chuan_bi_anh images
```

QtSvg chi can cho cong cu desktop nay, khong them vao BasicApp hay Pi.
Nguon/giay phep icon nam trong `images/LICENSE-hazard.txt`.
Cong cu nay khong duoc lien ket vao BasicApp va khong chay tren Pi.
Build lai binary sau khi thay anh de cap nhat resource nhung. Deploy tu Qt
Creator van cai `prepared_assets` de tuong thich, nhung file ngoai khong
con bat buoc. Neu muon dung file ngoai thay cho ban nhung, dat tai
`/home/ras/BasicApp/bin/images/da_chuan_bi`.

## Kiem thu

```sh
rcc images.qrc -o /tmp/cluster_images.cpp
g++ -std=c++11 -fPIC -I. $(pkg-config --cflags Qt5Quick) \
  tests/kiem_thu_nap_anh.cpp ma_nguon/nha_cung_cap_anh.cpp \
  /tmp/cluster_images.cpp \
  -o /tmp/kiem_thu_nap_anh $(pkg-config --libs Qt5Quick)
QT_QPA_PLATFORM=offscreen /tmp/kiem_thu_nap_anh images
```

Test so sanh pixel va alpha cua tat ca 16 anh voi PNG tham chieu, xac nhan
cache dung chung vung pixel qua nhieu requestedSize, khong co pooled task
do provider tao, tu choi file thieu/sai/truncated va duong dan vuot thu muc.
Test lap lai voi thu muc ngoai khong ton tai, so sanh du 16 anh nhung voi
PNG goc, thu khung ngoai bi hong va doi tat ca QML Image bat dong bo dat
trang thai Ready khi chi co tai nguyen nhung trong binary.

## Xac minh tren Pi sau deploy

```sh
ECU_IMAGE_DIAGNOSTICS=1 /home/ras/BasicApp/bin/BasicApp -platform eglfs
```

Log phai co `Cluster build: bundled-images-v4`, GL_RENDERER V3D, roi
`Prepared dashboard image: ... loaded once in ... ms`, QML loaded va first
frame swapped. Duong dan `:/images/da_chuan_bi/...` cho biet dang doc anh
nhung trong binary. Moi anh chi nap mot lan trong vong doi provider. Sau khi
cho khoang 30 giay, xem `top -H -p <PID>`; nhap nhay/cap nhat CAN khong
duoc tao log nap anh moi. So sanh CPU luc khoi dong va khi on dinh rieng.
300% CPU la xap xi 3 nhan, tuong duong 75% tong nang luc cua Pi 4 nhan.

Neu CPU pooled van cao, lay backtrace moi de xac dinh stack da chuyen sang
dau; khong ket luan moi tai CPU la render software khi GL_RENDERER da la
V3D. Anh decode/convert tren CPU va render scene tren GPU la hai cong viec
khac nhau. Khong gioi han global QThreadPool de che trieu chung.

Da kiem thu pixel/cache tren Ubuntu va build cross aarch64. Chua co so do
CPU/GPU sau sua tren Pi vi SSH toi Pi khong ket noi duoc trong phien nay.
Repo CAN duoc doi chieu tai 1888e1e; khong co thay doi firmware CAN cho
loi nap anh nay.
