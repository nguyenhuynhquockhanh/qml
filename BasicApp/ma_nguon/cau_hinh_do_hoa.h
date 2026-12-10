#pragma once

class QQuickWindow;

// Goi truoc khi tao QGuiApplication de giu nguyen render path tren Pi.
bool cauHinhDoHoa(int argc, char *argv[]);

// Call after QGuiApplication, before creating CAN/QML objects. actualEglfs must
// come from QGuiApplication::platformName(), including the platform default.
// Returns false when a usable hardware context cannot be verified on EGLFS.
bool verifyGpuBeforeQml(bool actualEglfs);

// Attach on the GUI thread before the window initializes its scene graph.
// Renderer inspection itself runs on the render thread with its GL context current.
void attachGpuDiagnostics(QQuickWindow *window, bool eglfs);
