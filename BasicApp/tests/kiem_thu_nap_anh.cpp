#include "ma_nguon/nha_cung_cap_anh.h"
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QThreadPool>
#include <QDebug>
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
    QCoreApplication app(argc, argv);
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
    QDir(temporary.path()).mkdir("da_chuan_bi");
    QFile invalid(temporary.path() + "/da_chuan_bi/bad.argb");
    require(invalid.open(QIODevice::WriteOnly), "Cannot create invalid fixture");
    invalid.write("CLARGB1 4096 4096\nshort");
    invalid.close();
    NhaCungCapAnh invalidProvider(temporary.path());
    require(invalidProvider.requestImage("bad.png", nullptr, {}).isNull(), "Truncated image accepted");
    qInfo() << "PASS:" << expected.size() << "prepared assets, alpha/pixel equality, cache and invalid input";
}
