#include "nha_cung_cap_anh.h"

#include <QDebug>
#include <QImage>
#include <QFile>
#include <QMutexLocker>
#include <QElapsedTimer>

namespace {
QImage readPreparedImage(const QString &path)
{
    QFile file(path);
    if (!file.exists())
        return {};
    if (!file.open(QIODevice::ReadOnly)) {
        qWarning() << "Cannot load prepared dashboard image:" << path
                   << file.errorString();
        return {};
    }
    // CLARGB1: header ASCII, sau do la pixel BGRA premultiplied little-endian.
    const QList<QByteArray> header = file.readLine(80).trimmed().split(' ');
    bool widthOk = false, heightOk = false;
    const int width = header.value(1).toInt(&widthOk);
    const int height = header.value(2).toInt(&heightOk);
    if (header.size() != 3 || header[0] != "CLARGB1" || !widthOk || !heightOk
            || width <= 0 || height <= 0 || width > 4096 || height > 4096
            || file.size() - file.pos() != qint64(width) * height * 4
            || Q_BYTE_ORDER != Q_LITTLE_ENDIAN) {
        qWarning() << "Invalid prepared dashboard image:" << path;
        return {};
    }
    QImage image(width, height, QImage::Format_ARGB32_Premultiplied);
    if (image.isNull() || file.read(reinterpret_cast<char *>(image.bits()),
                                   image.sizeInBytes()) != image.sizeInBytes()) {
        qWarning() << "Cannot read prepared dashboard pixels:" << path;
        return {};
    }
    return image;
}
}

NhaCungCapAnh::NhaCungCapAnh(const QString &assetDirectory)
    : QQuickImageProvider(QQuickImageProvider::Image,
                          QQmlImageProviderBase::ForceAsynchronousImageLoading),
      m_assetDirectory(assetDirectory)
{
}

QImage NhaCungCapAnh::requestImage(const QString &id, QSize *size,
                                   const QSize &requestedSize)
{
    Q_UNUSED(requestedSize)
    if (size)
        *size = QSize();
    // Chi chap nhan ten file trong thu muc tai nguyen da chuan bi.
    if (id.contains('/') || id.contains('\\') || !id.endsWith(".png"))
        return {};

    QMutexLocker lock(&m_mutex);
    const auto cached = m_cache.constFind(id);
    if (cached != m_cache.constEnd()) {
        if (size)
            *size = cached->size();
        return *cached;
    }

    QElapsedTimer elapsed;
    elapsed.start();
    const QString suffix = QStringLiteral("/da_chuan_bi/")
            + id.left(id.size() - 4) + QStringLiteral(".argb");
    QString path = m_assetDirectory + suffix;
    QImage image = readPreparedImage(path);
    if (image.isNull()) {
        // Ban sao di kem binary phuc hoi anh khi Qt Creator chi deploy executable,
        // hoac khi thu muc anh ben ngoai bi thieu/hong.
        path = QStringLiteral(":/images") + suffix;
        image = readPreparedImage(path);
    }
    if (image.isNull()) {
        qWarning() << "Dashboard image unavailable in external and bundled assets:" << id;
        return {};
    }
    // Khong decode PNG, scale hay convertToFormat trong tien trinh tren Pi.
    // Qt Quick cung nhan dung format nay ma khong premultiply lai.
    m_cache.insert(id, image);
    if (size)
        *size = image.size();
    if (qEnvironmentVariableIsSet("ECU_IMAGE_DIAGNOSTICS"))
        qInfo() << "Prepared dashboard image:" << id << image.size() << path
                << "loaded once in" << elapsed.elapsed() << "ms";
    return image;
}
