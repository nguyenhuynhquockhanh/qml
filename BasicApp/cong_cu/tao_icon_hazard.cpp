// Cong cu desktop; Pi chi nap PNG/ARGB da tao san, khong can QtSvg.
#include <QGuiApplication>
#include <QSvgRenderer>
#include <QImage>
#include <QPainter>
#include <QDir>
#include <QDebug>

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    if (argc != 2) {
        qCritical() << "Usage: tao_icon_hazard <BasicApp/images>";
        return 1;
    }
    const QDir directory(QString::fromLocal8Bit(argv[1]));
    QSvgRenderer renderer(directory.filePath("warning-hazard.svg"));
    if (!renderer.isValid()) return 1;
    QImage image(128, 128, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    { QPainter painter(&image); renderer.render(&painter); }
    return image.save(directory.filePath("warning-hazard.png")) ? 0 : 1;
}
