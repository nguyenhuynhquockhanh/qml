#pragma once

class QQuickWindow;

// Goi truoc khi tao QGuiApplication de giu nguyen render path tren Pi.
bool cauHinhDoHoa(int argc, char *argv[]);

// Attach on the GUI thread before the window initializes its scene graph.
// Renderer inspection itself runs on the render thread with its GL context current.
void attachGpuDiagnostics(QQuickWindow *window, bool eglfs);
