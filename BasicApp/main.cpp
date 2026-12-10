#include <QCoreApplication>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickWindow>

#include "ma_nguon/cau_hinh_do_hoa.h"
#include "ma_nguon/du_lieu_cum_dong_ho.h"
#include "ma_nguon/nha_cung_cap_anh.h"
#include "ma_nguon/nguon_du_lieu_can.h"

#include <cmath>

namespace {
double positiveSetting(const char *name, double fallback)
{
    bool ok = false;
    const double value = qgetenv(name).toDouble(&ok);
    return ok && std::isfinite(value) && value > 0.0 ? value : fallback;
}
}

int main(int argc, char *argv[])
{
    const bool eglfs = cauHinhDoHoa(argc, argv);
    QGuiApplication app(argc, argv);

    const QByteArray configuredInterface = qgetenv("ECU_CAN_INTERFACE");
    const QString interfaceName = configuredInterface.isEmpty()
            ? QStringLiteral("can0")
            : QString::fromLocal8Bit(configuredInterface);

    EcuDataModel ecuData;
    CanTelemetrySource canSource(&ecuData, interfaceName);
    canSource.start();

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("piEglfs"), eglfs);
    engine.rootContext()->setContextProperty(QStringLiteral("ecuTelemetry"), &ecuData);
    engine.rootContext()->setContextProperty(QStringLiteral("tankLiters"),
                                             positiveSetting("ECU_TANK_LITERS", 45.0));
    engine.rootContext()->setContextProperty(QStringLiteral("fuelLitersPer100Km"),
                                             positiveSetting("ECU_FUEL_L_PER_100_KM", 7.0));
    if (eglfs) {
        engine.addImageProvider(QStringLiteral("dashboard"),
                                new NhaCungCapAnh(
                                    QCoreApplication::applicationDirPath()
                                    + QStringLiteral("/images")));
    }

    const QUrl url(QStringLiteral("qrc:/main.qml"));
    QObject::connect(&engine, &QQmlApplicationEngine::objectCreated,
                     &app, [eglfs](QObject *obj, const QUrl &) {
        if (auto *window = qobject_cast<QQuickWindow *>(obj))
            attachGpuDiagnostics(window, eglfs);
    });
    QObject::connect(&engine, &QQmlApplicationEngine::objectCreated,
                     &app, [url](QObject *obj, const QUrl &objUrl) {
        if (!obj && url == objUrl)
            QCoreApplication::exit(-1);
    }, Qt::QueuedConnection);
    engine.load(url);

    return app.exec();
}
