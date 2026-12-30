#include "ConverterController.h"
#include "FileIconProvider.h"
#include "ViewerController.h"
#include "ViewportItem.h"

#include <QCommandLineParser>
#include <QDebug>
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
    QCommandLineOption screenshotOpt(
        QStringLiteral("screenshot"),
        QStringLiteral("Capture viewport PNG to <path> after the model loads and exits."),
        QStringLiteral("path"));
    QCommandLineOption animTimeOpt(
        QStringLiteral("anim-time"),
        QStringLiteral("Seek animation to <seconds> before capturing screenshot."),
        QStringLiteral("seconds"));
    QCommandLineOption camPresetOpt(
        QStringLiteral("camera-preset"),
        QStringLiteral("Apply camera preset index (0=Iso, 1=Front, 2=Back, 3=Left, 4=Right, 5=Top, 6=Bottom)."),
        QStringLiteral("index"));
    QCommandLineOption lightPresetOpt(
        QStringLiteral("lighting-preset"),
        QStringLiteral("Apply lighting rig preset (0=Neutral, 1=Rim, 2=HardKey)."),
        QStringLiteral("index"));
    QCommandLineOption lightAzimuthOpt(
        QStringLiteral("light-azimuth"),
        QStringLiteral("Set key light azimuth in degrees."),
        QStringLiteral("deg"));
    QCommandLineOption hdrOpt(
        QStringLiteral("hdr"),
        QStringLiteral("Load an equirectangular .hdr environment map."),
        QStringLiteral("path"));
    QCommandLineOption settleOpt(
        QStringLiteral("settle-ms"),
        QStringLiteral("Milliseconds to wait for progressive uploads before capturing screenshot (default 800)."),
        QStringLiteral("ms"),
        QStringLiteral("800"));
    parser.addOption(smokeQuitOpt);
    parser.addOption(screenshotOpt);
    parser.addOption(animTimeOpt);
    parser.addOption(camPresetOpt);
    parser.addOption(lightPresetOpt);
    parser.addOption(lightAzimuthOpt);
    parser.addOption(hdrOpt);
    parser.addOption(settleOpt);
    parser.addPositionalArgument(QStringLiteral("model"), QStringLiteral("Optional 3D model file to open on startup."));
    parser.process(app);

    qmlRegisterType<ViewportItem>("PrismView", 1, 0, "ViewportItem");

    ViewerController controller;
    pv::ConverterController converter;

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("viewer"), &controller);
    engine.rootContext()->setContextProperty(QStringLiteral("converter"), &converter);
    engine.addImageProvider(QStringLiteral("fileicon"), new FileIconProvider());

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

    if (parser.isSet(hdrOpt)) {
        controller.loadEnvironmentHdr(parser.value(hdrOpt));
    }
    if (parser.isSet(lightPresetOpt)) {
        bool ok = false;
        const int idx = parser.value(lightPresetOpt).toInt(&ok);
        if (ok) controller.setLightingPreset(idx);
    }
    if (parser.isSet(lightAzimuthOpt)) {
        bool ok = false;
        const double deg = parser.value(lightAzimuthOpt).toDouble(&ok);
        if (ok) controller.setLightAzimuth(deg);
    }

    const QStringList args = parser.positionalArguments();
    if (!args.isEmpty()) {
        controller.openModel(args.first());
    }

    if (parser.isSet(screenshotOpt)) {
        const QString shotPath = parser.value(screenshotOpt);
        const int settleMs = std::max(100, parser.value(settleOpt).toInt());
        QObject::connect(&controller, &ViewerController::screenshotSaved, &app, [&app](const QString&) {
            QTimer::singleShot(50, &app, &QCoreApplication::quit);
        });
        // A model that fails to load never reports a change: exit instead of waiting for ever.
        QObject::connect(&controller, &ViewerController::errorChanged, &app, [&controller]() {
            if (controller.errorMessage().isEmpty()) return;
            qCritical().noquote() << controller.errorMessage();
            QCoreApplication::exit(1);
        });
        auto triggerCapture = [&]() {
            if (parser.isSet(camPresetOpt)) {
                bool ok = false;
                const int idx = parser.value(camPresetOpt).toInt(&ok);
                if (ok) controller.setCameraPreset(idx);
            }
            if (parser.isSet(animTimeOpt)) {
                bool ok = false;
                const double t = parser.value(animTimeOpt).toDouble(&ok);
                if (ok) controller.setAnimationTime(t);
            }
            QTimer::singleShot(settleMs, &controller, [&controller, shotPath]() {
                controller.saveScreenshot(shotPath, false);
            });
        };
        if (!args.isEmpty() && !controller.hasModel()) {
            QObject::connect(&controller, &ViewerController::modelChanged, &controller, triggerCapture, Qt::SingleShotConnection);
        } else {
            QTimer::singleShot(100, &controller, triggerCapture);
        }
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
