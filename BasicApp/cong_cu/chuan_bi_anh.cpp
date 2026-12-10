// Chay tren may phat trien, khong chay trong BasicApp tren Pi.
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QImage>
#include <QDebug>

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    if (app.arguments().size() != 2 || Q_BYTE_ORDER != Q_LITTLE_ENDIAN) {
        qCritical() << "Usage: chuan_bi_anh <BasicApp/images>; little-endian host required";
        return 1;
    }
    QDir directory(app.arguments()[1]);
    if (!directory.exists() || !directory.mkpath("da_chuan_bi"))
        return 1;
    const QStringList files = directory.entryList({"*.png"}, QDir::Files, QDir::Name);
    if (files.isEmpty())
        return 1;
    for (const QString &name : files) {
        QImage image(directory.filePath(name));
        if (image.isNull())
            return 1;
        // Icon nay hien toi da 36 logical px; 128 px du cho man 2.5K.
        if (name == "warning-hazard.png" || name == "warning-front-proximity.png")
            image = image.scaled(128, 128, Qt::KeepAspectRatio, Qt::SmoothTransformation);
        image = image.convertToFormat(QImage::Format_ARGB32_Premultiplied);
        QFile output(directory.filePath("da_chuan_bi/" + name.left(name.size() - 4) + ".argb"));
        if (!output.open(QIODevice::WriteOnly))
            return 1;
        const QByteArray header = "CLARGB1 " + QByteArray::number(image.width())
                + ' ' + QByteArray::number(image.height()) + '\n';
        if (output.write(header) != header.size()
                || output.write(reinterpret_cast<const char *>(image.constBits()),
                                image.sizeInBytes()) != image.sizeInBytes())
            return 1;
        qInfo() << name << image.size();
    }
    return 0;
}
