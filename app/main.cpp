#include "ViewerController.h"
#include "ViewportItem.h"

#include <QCommandLineParser>
#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QSurfaceFormat>
#include <QTimer>

#ifdef Q_OS_WIN
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shobjidl.h>
#endif

int main(int argc, char* argv[]) {
    // Request OpenGL 3.3 Core Profile with 4x MSAA for crisp viewport rendering.
    QSurfaceFormat format;
    format.setRenderableType(QSurfaceFormat::OpenGL);
    format.setVersion(3, 3);
    format.setProfile(QSurfaceFormat::CoreProfile);
    format.setDepthBufferSize(24);
    format.setStencilBufferSize(8);
    format.setSamples(4);
    QSurfaceFormat::setDefaultFormat(format);

    QQuickWindow::setGraphicsApi(QSGRendererInterface::OpenGL);
    QQuickStyle::setStyle(QStringLiteral("Basic"));

    QGuiApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("PrismView"));
    app.setOrganizationName(QStringLiteral("PrismView"));
    app.setApplicationVersion(QStringLiteral("0.1.0"));

#ifdef Q_OS_WIN
    // Stable AppUserModelID so the taskbar groups and pins PrismView with its own icon.
    SetCurrentProcessExplicitAppUserModelID(L"PrismView.Viewer.1");
#endif

    // Global icon: inherited by every top-level window, dialog and message box.
    app.setWindowIcon(QIcon(QStringLiteral(":/icons/prismview.ico")));

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("PrismView — Native 3D Model Viewer"));
    parser.addHelpOption();
    parser.addVersionOption();
    QCommandLineOption smokeQuitOpt(
        QStringLiteral("smoke-quit-ms"),
        QStringLiteral("Auto-exit after N milliseconds (used for automated startup smoke testing)."),
        QStringLiteral("ms"));
    parser.addOption(smokeQuitOpt);
    parser.addPositionalArgument(QStringLiteral("model"), QStringLiteral("Optional 3D model file to open on startup."));
    parser.process(app);

    qmlRegisterType<ViewportItem>("PrismView", 1, 0, "ViewportItem");

    ViewerController controller;

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("viewer"), &controller);

    QObject::connect(
        &engine,
        &QQmlApplicationEngine::objectCreationFailed,
        &app,
        []() { QCoreApplication::exit(-1); },
        Qt::QueuedConnection);

    engine.loadFromModule(QStringLiteral("PrismViewApp"), QStringLiteral("Main"));
    if (engine.rootObjects().isEmpty()) {
        return -1;
    }

    const QStringList args = parser.positionalArguments();
    if (!args.isEmpty()) {
        controller.openModel(args.first());
    }

    if (parser.isSet(smokeQuitOpt)) {
        bool ok = false;
        const int ms = parser.value(smokeQuitOpt).toInt(&ok);
        if (ok && ms >= 0) {
            QTimer::singleShot(ms, &app, &QCoreApplication::quit);
        }
    }

    return app.exec();
}
