#include "cau_hinh_do_hoa.h"

#include <QByteArray>
#include <QCoreApplication>
#include <QDebug>
#include <QElapsedTimer>
#include <QMetaObject>
#include <QOffscreenSurface>
#include <QOpenGLContext>
#include <QOpenGLFunctions>
#include <QQuickWindow>
#include <QSGRendererInterface>
#include <QSurfaceFormat>

namespace {
void configureEglfsRenderDefaults()
{
    if (qgetenv("QSG_RENDER_LOOP").isEmpty())
        qputenv("QSG_RENDER_LOOP", "basic");
    qputenv("QT_QPA_EGLFS_SWAPINTERVAL", "1");
    QSurfaceFormat format;
    format.setRenderableType(QSurfaceFormat::OpenGLES);
    format.setVersion(2, 0);
    format.setSwapBehavior(QSurfaceFormat::DoubleBuffer);
    format.setSwapInterval(1);
    QSurfaceFormat::setDefaultFormat(format);
}

void stopForGraphicsError(const QString &reason)
{
    qCritical().noquote() << "Dashboard graphics error:" << reason;
    // This may be called from the render thread. Exit through the GUI event loop.
    QMetaObject::invokeMethod(QCoreApplication::instance(), [] {
        QCoreApplication::exit(2);
    }, Qt::QueuedConnection);
}

bool isSoftwareRenderer(const QByteArray &renderer)
{
    const QByteArray name = renderer.toLower();
    return name.contains("llvmpipe") || name.contains("softpipe")
            || name.contains("swrast") || name.contains("software")
            || name.contains("swiftshader") || name.contains("gdi generic")
            || name.contains("basic render driver") || name.contains("warp");
}

QString glString(QOpenGLFunctions *functions, GLenum name)
{
    const GLubyte *value = functions->glGetString(name);
    return value ? QString::fromLatin1(reinterpret_cast<const char *>(value))
                 : QString();
}
}

bool cauHinhDoHoa(int argc, char *argv[])
{
    bool eglfs = qgetenv("QT_QPA_PLATFORM").startsWith("eglfs");
    for (int i = 1; i + 1 < argc; ++i) {
        if (qstrcmp(argv[i], "-platform") == 0) {
            // The explicit command line platform takes precedence over the environment.
            eglfs = QByteArray(argv[i + 1]).startsWith("eglfs");
            break;
        }
    }

    // EGLFS KMS + OpenGL ES. Basic is the compatibility default on this Pi;
    // the CAN receiver still has its own thread and GPU shaders stay enabled.
    if (eglfs) {
        if (qgetenv("QT_QPA_EGLFS_INTEGRATION").isEmpty())
            qputenv("QT_QPA_EGLFS_INTEGRATION", "eglfs_kms");
        if (qgetenv("QT_QPA_EGLFS_HIDECURSOR").isEmpty())
            qputenv("QT_QPA_EGLFS_HIDECURSOR", "1");
        // Do not allow an inherited swapinterval=0 to produce an unthrottled loop.
        configureEglfsRenderDefaults();
        QCoreApplication::setAttribute(Qt::AA_UseOpenGLES);
    }

    QCoreApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
    QQuickWindow::setSceneGraphBackend(QSGRendererInterface::OpenGL);
    return eglfs;
}

bool verifyGpuBeforeQml(bool actualEglfs)
{
    if (!actualEglfs)
        return true;

    // Qt can select EGLFS as its default platform even without an env/CLI flag.
    // These defaults are still applied before the first context/Quick window.
    configureEglfsRenderDefaults();
    QElapsedTimer elapsed;
    elapsed.start();
    qInfo() << "Dashboard GPU preflight +" << elapsed.elapsed()
            << "ms: creating OpenGL ES context before QML";

    QOpenGLContext context;
    context.setFormat(QSurfaceFormat::defaultFormat());
    if (!context.create()) {
        qCritical() << "Dashboard GPU preflight failed: cannot create OpenGL ES context."
                      " Check the Pi KMS/V3D/Mesa and EGLFS driver installation.";
        return false;
    }

    QOffscreenSurface surface;
    surface.setFormat(context.format());
    qInfo() << "Dashboard GPU preflight +" << elapsed.elapsed()
            << "ms: creating EGL offscreen surface";
    surface.create();
    qInfo() << "Dashboard GPU preflight +" << elapsed.elapsed()
            << "ms: making offscreen context current";
    if (!surface.isValid() || !context.makeCurrent(&surface)) {
        qCritical() << "Dashboard GPU preflight failed: cannot make an EGL offscreen surface current."
                      " Check EGLFS/Mesa support and permissions for /dev/dri."
                      " QML has not been loaded.";
        return false;
    }

    QOpenGLFunctions *functions = context.functions();
    const QString vendor = glString(functions, GL_VENDOR);
    const QString renderer = glString(functions, GL_RENDERER);
    const QString version = glString(functions, GL_VERSION);
    qInfo().noquote() << "Dashboard GPU preflight GL_VENDOR:" << vendor;
    qInfo().noquote() << "Dashboard GPU preflight GL_RENDERER:" << renderer;
    qInfo().noquote() << "Dashboard GPU preflight GL_VERSION:" << version;
    context.doneCurrent();

    if (renderer.isEmpty()) {
        qCritical() << "Dashboard GPU preflight failed: GL_RENDERER is empty; QML has not been loaded.";
        return false;
    }
    if (isSoftwareRenderer(renderer.toLatin1())) {
        if (qgetenv("ECU_ALLOW_SOFTWARE_GL") != "1") {
            qCritical().noquote()
                    << "Dashboard GPU preflight rejected CPU renderer:" << renderer
                    << ". Fix the Pi V3D/Mesa/EGLFS driver path before loading the dashboard."
                       " ECU_ALLOW_SOFTWARE_GL=1 is a diagnostic override only.";
            return false;
        }
        qWarning().noquote() << "Dashboard GPU preflight software override enabled:" << renderer;
    }

    qInfo() << "Dashboard GPU preflight finished in" << elapsed.elapsed() << "ms";
    return true;
}

void attachGpuDiagnostics(QQuickWindow *window, bool eglfs)
{
    if (!window)
        return;

    QObject::connect(window, &QQuickWindow::sceneGraphError, window,
                     [](QQuickWindow::SceneGraphError, const QString &message) {
        stopForGraphicsError(message);
    }, Qt::QueuedConnection);

    QObject::connect(window, &QQuickWindow::sceneGraphInitialized, window, [eglfs] {
        QOpenGLContext *context = QOpenGLContext::currentContext();
        if (!context) {
            if (eglfs)
                stopForGraphicsError(QStringLiteral(
                    "No OpenGL context. The Pi dashboard requires OpenGL ES; "
                    "check QT_QUICK_BACKEND and the EGLFS/Mesa installation."));
            return;
        }

        QOpenGLFunctions *functions = context->functions();
        const QString vendor = glString(functions, GL_VENDOR);
        const QString renderer = glString(functions, GL_RENDERER);
        const QString version = glString(functions, GL_VERSION);
        qInfo().noquote() << "Dashboard GL_VENDOR:" << vendor;
        qInfo().noquote() << "Dashboard GL_RENDERER:" << renderer;
        qInfo().noquote() << "Dashboard GL_VERSION:" << version;
        qInfo().noquote() << "Dashboard requested render loop:"
                         << qgetenv("QSG_RENDER_LOOP") << "; requested swap interval:"
                         << context->format().swapInterval();

        if (eglfs && renderer.isEmpty()) {
            stopForGraphicsError(QStringLiteral("Cannot identify the OpenGL renderer."));
        } else if (isSoftwareRenderer(renderer.toLatin1())) {
            if (eglfs && qgetenv("ECU_ALLOW_SOFTWARE_GL") != "1") {
                stopForGraphicsError(QStringLiteral(
                    "CPU OpenGL renderer detected (%1). Fix the Pi V3D/Mesa/EGLFS "
                    "driver path. ECU_ALLOW_SOFTWARE_GL=1 is a diagnostic override only.")
                    .arg(renderer));
            } else {
                qWarning().noquote() << "Dashboard is using CPU OpenGL rendering:" << renderer;
            }
        }
    }, Qt::DirectConnection);
}
