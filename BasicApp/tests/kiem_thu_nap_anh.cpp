#include "ma_nguon/nha_cung_cap_anh.h"
#include <QGuiApplication>
#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QThreadPool>
#include <QDebug>
#include <QResource>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QElapsedTimer>
#include <QThread>
#include <cstdlib>

static void require(bool condition, const char *message)
{
    if (!condition) {
        qCritical() << message;
        std::exit(1);
    }
}

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    require(app.arguments().size() == 2, "Provide BasicApp/images directory");
    const QDir directory(app.arguments()[1]);
    NhaCungCapAnh provider(directory.absolutePath());
    require(provider.flags().testFlag(QQmlImageProviderBase::ForceAsynchronousImageLoading),
            "Provider must load asynchronously");
    // Tao tham chieu tren desktop truoc khi kiem tra worker cua provider.
    QHash<QString, QImage> expected;
    for (const QString &name : directory.entryList({"*.png"}, QDir::Files)) {
        QImage image(directory.filePath(name));
        if (name == "warning-hazard.png" || name == "warning-front-proximity.png")
            image = image.scaled(128, 128, Qt::KeepAspectRatio, Qt::SmoothTransformation);
        expected.insert(name, image.convertToFormat(QImage::Format_ARGB32_Premultiplied));
    }
    require(!expected.isEmpty(), "No input assets");
    QThreadPool::globalInstance()->waitForDone();
    for (auto it = expected.constBegin(); it != expected.constEnd(); ++it) {
        QSize size;
        const QImage image = provider.requestImage(it.key(), &size, QSize());
        require(image == it.value() && size == image.size(), "Prepared pixels differ from PNG");
        require(image.format() == QImage::Format_ARGB32_Premultiplied, "Unexpected texture format");
        const QImage cached = provider.requestImage(it.key(), nullptr, QSize(32, 32));
        require(cached.constBits() == image.constBits(), "Repeated request must share cached pixels");
        require(QThreadPool::globalInstance()->activeThreadCount() == 0, "Provider started pooled work");
    }
    require(provider.requestImage("../cluster-bezel.png", nullptr, {}).isNull(), "Traversal accepted");
    require(provider.requestImage("missing.png", nullptr, {}).isNull(), "Missing image accepted");
    QTemporaryDir temporary;
    require(temporary.isValid(), "Cannot create temporary directory");
    // Mo phong Pi chi duoc copy binary: khong co bat ky thu muc anh ben ngoai nao.
    NhaCungCapAnh bundledProvider(temporary.path() + "/no-external-images");
    for (auto it = expected.constBegin(); it != expected.constEnd(); ++it) {
        const QString path = ":/images/da_chuan_bi/" + it.key().left(it.key().size() - 4) + ".argb";
        const QResource resource(path);
        require(resource.isValid() && resource.compressionAlgorithm() == QResource::NoCompression,
                "Prepared image must be embedded without compression");
        QSize size;
        const QImage image = bundledProvider.requestImage(it.key(), &size, {});
        require(image == it.value() && size == image.size(), "Bundled fallback lost image/alpha");
        require(QThreadPool::globalInstance()->activeThreadCount() == 0, "Bundled fallback started pooled work");
    }
    QDir(temporary.path()).mkdir("da_chuan_bi");
    QFile invalid(temporary.path() + "/da_chuan_bi/bad.argb");
    require(invalid.open(QIODevice::WriteOnly), "Cannot create invalid fixture");
    invalid.write("CLARGB1 4096 4096\nshort");
    invalid.close();
    NhaCungCapAnh invalidProvider(temporary.path());
    require(invalidProvider.requestImage("bad.png", nullptr, {}).isNull(), "Truncated image accepted");
    require(QFile::copy(invalid.fileName(), temporary.path() + "/da_chuan_bi/cluster-bezel.argb"),
            "Cannot create corrupted external bezel fixture");
    require(invalidProvider.requestImage("cluster-bezel.png", nullptr, {}) == expected["cluster-bezel.png"],
            "Corrupted external image must recover from bundled resource");

    // Kiem tra ca duong QML asynchronous, khong chi goi provider truc tiep.
    QQmlEngine engine;
    engine.addImageProvider("dashboard", new NhaCungCapAnh(temporary.path() + "/no-external-images"));
    QList<QObject *> images;
    for (auto it = expected.constBegin(); it != expected.constEnd(); ++it) {
        QQmlComponent component(&engine);
        component.setData("import QtQuick 2.15\nImage { width:32; height:32; asynchronous:true; "
                          "source: \"image://dashboard/" + it.key().toUtf8() + "\" }", QUrl());
        QObject *image = component.create();
        if (!image)
            qCritical() << component.errors();
        require(image != nullptr, "QML Image creation failed");
        images.append(image);
    }
    QElapsedTimer deadline;
    deadline.start();
    bool ready = false;
    while (!ready && deadline.elapsed() < 5000) {
        QCoreApplication::processEvents();
        ready = true;
        for (QObject *image : images) {
            require(image->property("status").toInt() != 3, "QML Image entered Error state");
            ready = ready && image->property("status").toInt() == 1; // Image.Ready
        }
        if (!ready)
            QThread::msleep(5);
    }
    require(ready, "QML images failed to load asynchronously from bundled assets");
    qDeleteAll(images);
    QQmlComponent lampComponent(&engine, QUrl::fromLocalFile(directory.absoluteFilePath("../qml/Den_tin_hieu.qml")));
    QObject *lamps = lampComponent.createWithInitialProperties({
        {"imagePrefix", "image://dashboard/"}, {"blindLeftActive", true}, {"blindRightActive", false}
    });
    require(lamps != nullptr, "Cannot create signal lamp component");
    QObject *left = lamps->findChild<QObject *>("blindSpotLeftIndicator");
    QObject *right = lamps->findChild<QObject *>("blindSpotRightIndicator");
    require(left && right, "Cannot find blind-spot indicators");
    require(!left->property("active").toBool() && right->property("active").toBool(),
            "Default blind-spot calibration must swap the two received sides");
    lamps->setProperty("blindLeftActive", false);
    lamps->setProperty("blindRightActive", true);
    require(left->property("active").toBool() && !right->property("active").toBool(),
            "Opposite blind-spot input must light the left side only");
    lamps->setProperty("swapBlindSides", false);
    require(!left->property("active").toBool() && right->property("active").toBool(),
            "Wire-order configuration must preserve protocol left/right");
    delete lamps;
    qInfo() << "PASS:" << expected.size()
            << "images: external/bundled pixels, missing deployment, corrupt fallback, async QML Ready, blind sides";
}
