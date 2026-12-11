#include <QCoreApplication>
#include <QDebug>
#include <QElapsedTimer>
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
    cauHinhDoHoa(argc, argv);
    QGuiApplication app(argc, argv);
    QElapsedTimer startup;
    startup.start();
    // The platform may default to EGLFS without an environment variable/argument.
    const bool eglfs = QGuiApplication::platformName().startsWith(QStringLiteral("eglfs"));
    qInfo().noquote() << "Cluster build: continuous-road-v6; platform:"
                     << QGuiApplication::platformName();
    if (!verifyGpuBeforeQml(eglfs))
        return 2;
    qInfo() << "Startup GPU preflight complete at" << startup.elapsed() << "ms";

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
    engine.rootContext()->setContextProperty(QStringLiteral("swapBlindSpotSides"),
                                             qgetenv("ECU_SWAP_BLIND_SIDES") != "0");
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
    qInfo() << "Startup loading native GPU scene at" << startup.elapsed() << "ms";
    engine.load(url);
    qInfo() << "Startup QML loaded at" << startup.elapsed() << "ms";
    if (!engine.rootObjects().isEmpty()) {
        if (auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first())) {
            QObject::connect(window, &QQuickWindow::frameSwapped, &app,
                             [startup]() mutable {
                static bool firstFrame = true;
                if (firstFrame) {
                    firstFrame = false;
                    qInfo() << "Startup first frame swapped at" << startup.elapsed() << "ms";
                }
            });
        }
    }

    return app.exec();
}
