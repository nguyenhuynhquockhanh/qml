QT += quick

CONFIG += c++11

# The following define makes your compiler emit warnings if you use
# any Qt feature that has been marked deprecated (the exact warnings
# depend on your compiler). Refer to the documentation for the
# deprecated API to know how to port your code away from it.
DEFINES += QT_DEPRECATED_WARNINGS

# You can also make your code fail to compile if it uses deprecated APIs.
# In order to do so, uncomment the following line.
# You can also select to disable deprecated APIs only up to a certain version of Qt.
#DEFINES += QT_DISABLE_DEPRECATED_BEFORE=0x060000    # disables all the APIs deprecated before Qt 6.0.0

SOURCES += \
        main.cpp \
        ma_nguon/cau_hinh_do_hoa.cpp \
        ma_nguon/nha_cung_cap_anh.cpp \
        ma_nguon/du_lieu_cum_dong_ho.cpp \
        ma_nguon/giai_ma_can.cpp \
        ma_nguon/nguon_du_lieu_can.cpp

HEADERS += \
        ma_nguon/cau_hinh_do_hoa.h \
        ma_nguon/nha_cung_cap_anh.h \
        ma_nguon/du_lieu_cum_dong_ho.h \
        ma_nguon/bo_dem_can.h \
        ma_nguon/giai_ma_can.h \
        ma_nguon/nguon_du_lieu_can.h

RESOURCES += qml.qrc \
    images.qrc

# Additional import path used to resolve QML modules in Qt Creator's code model
QML_IMPORT_PATH =

# Additional import path used to resolve QML modules just for Qt Quick Designer
QML_DESIGNER_IMPORT_PATH =

# Default rules for deployment.
#qnx: target.path = /tmp/$${TARGET}/bin
#else: unix:!android: target.path = /opt/$${TARGET}/bin
#!isEmpty(target.path): INSTALLS += target
target.path = /home/ras/BasicApp/bin

# Anh goc duoc giu cho qmlscene; anh premultiplied da nhung vao images.qrc.
# File rieng la tuy chon, binary tu co du icon, xe va khung khi deploy len Pi.
runtime_assets.files = \
    images/cluster-bezel.png \
    images/vehicle-top-display.png \
    images/blind-spot-left.png \
    images/blind-spot-right.png \
    images/fuel-pump.png \
    images/coolant-temperature.png \
    images/warning-headlamp.png \
    images/warning-battery.png \
    images/warning-tire.png \
    images/warning-brake-left.png \
    images/warning-engine.png \
    images/warning-seatbelt.png \
    images/warning-oil.png \
    images/warning-brake-right.png
runtime_assets.files += \
    images/warning-hazard.png \
    images/LICENSE-hazard.txt \
    images/warning-front-proximity.png
runtime_assets.path = /home/ras/BasicApp/bin/images

# Pixel premultiplied duoc chuan bi tren desktop; Pi khong convert anh luc load.
prepared_assets.files = $$files($$PWD/images/da_chuan_bi/*.argb)
isEmpty(prepared_assets.files): error("Missing prepared images: see TOI_UU_NAP_ANH.md")
prepared_assets.path = /home/ras/BasicApp/bin/images/da_chuan_bi

can_service.files = cau_hinh_can0.service
can_service.path = /home/ras/BasicApp

can_diagnostics.files = \
    cong_cu/thu_thap_loi_can.py \
    cong_cu/ghi_spi_can.py \
    cong_cu/phan_tich_khoang_hut_can.py
can_diagnostics.path = /home/ras/BasicApp/cong_cu

INSTALLS += target runtime_assets prepared_assets can_service can_diagnostics

# Cấu hình Sysroot và Cross-Compiler chuẩn cho Pi 4 (aarch64)
QMAKE_SYSROOT = /home/khanhne/rpi-qt/sysroot
QMAKE_CC = /home/khanhne/rpi-qt/tools/cross-pi-gcc/bin/aarch64-linux-gnu-gcc
QMAKE_CXX = /home/khanhne/rpi-qt/tools/cross-pi-gcc/bin/aarch64-linux-gnu-g++
QMAKE_LINK = /home/khanhne/rpi-qt/tools/cross-pi-gcc/bin/aarch64-linux-gnu-g++

# 1. Chỉ định thư mục tìm thư viện chính
QMAKE_LIBDIR += $$QMAKE_SYSROOT/usr/lib/aarch64-linux-gnu
QMAKE_LIBDIR += $$QMAKE_SYSROOT/lib/aarch64-linux-gnu
QMAKE_LIBDIR += /home/khanhne/rpi-qt/qt5.15/lib

# 2. Chỉ định thư mục tìm thư viện phụ thuộc ngầm
QMAKE_LFLAGS += --sysroot=$$QMAKE_SYSROOT
QMAKE_LFLAGS += -Wl,-rpath-link,$$QMAKE_SYSROOT/lib/aarch64-linux-gnu
QMAKE_LFLAGS += -Wl,-rpath-link,$$QMAKE_SYSROOT/usr/lib/aarch64-linux-gnu
QMAKE_LFLAGS += -Wl,-rpath-link,$$QMAKE_SYSROOT/usr/lib/aarch64-linux-gnu/mesa
QMAKE_LFLAGS += -Wl,-rpath-link,/home/khanhne/rpi-qt/qt5.15/lib

QMAKE_CFLAGS += --sysroot=$$QMAKE_SYSROOT
QMAKE_CXXFLAGS += --sysroot=$$QMAKE_SYSROOT
