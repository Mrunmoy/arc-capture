#include "../simulator/Camera.hpp"
#include "CloudView.hpp"
#include "Studio.hpp"
#include <QDir>
#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickImageProvider>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QStandardPaths>

#ifdef Q_OS_WIN
#include <qt_windows.h>
#include <shobjidl.h>
#endif

#include "CameraProvider.hpp"

int main(int argc, char** argv)
{
#ifdef Q_OS_WIN
    SetCurrentProcessExplicitAppUserModelID(L"Mrunmoy.ArcCapture.Desktop");
#endif
    QGuiApplication app(argc, argv);
    app.setApplicationName("Arc Capture");
    QIcon icon(":/Software/dashboard/arc-capture.png");
#ifdef Q_OS_WIN
    // Keep the dedicated small frames when Windows requests title bar and taskbar icons.
    icon.addFile(":/Software/dashboard/arc-capture.ico");
#endif
    app.setWindowIcon(icon);
    QQuickStyle::setStyle("Basic");
    qmlRegisterType<CloudView>("Arc", 1, 0, "CloudView");
    auto root = qEnvironmentVariable(
        "ARC_DATA",
        QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation) + "/scans");
    Studio studio(root);
    const auto args = app.arguments();
    if (args.contains("--trial"))
    {
        auto positional = args.mid(1);
        positional.removeAll("--trial");
        positional.removeAll("--dense");
        if (positional.size() != 1 || !QDir(positional.first()).exists())
            return 2;
        bool started = false;
        QObject::connect(&studio, &Studio::changed, &app,
                         [&]
                         {
                             qInfo() << studio.state() << studio.property("message");
                             if (studio.state() != "Reviewing")
                                 return;
                             if (!started && studio.saved() >= 3)
                             {
                                 started = true;
                                 studio.align(args.contains("--dense"));
                             }
                             else
                             {
                                 const bool ok =
                                     studio.property("cloud").toUrl().isValid() &&
                                     (!args.contains("--dense") ||
                                      studio.property("message").toString().contains("Mesh ready"));
                                 QTimer::singleShot(0, &app, [&, ok] { app.exit(ok ? 0 : 1); });
                             }
                         });
        studio.importFolder(QUrl::fromLocalFile(QDir(positional.first()).absolutePath()));
        if (studio.state() != "Importing")
            return 1;
        return app.exec();
    }
    studio.discovery()->start();
    QQmlApplicationEngine engine;
    engine.addImageProvider("camera", new CameraProvider);
    engine.rootContext()->setContextProperty("studio", &studio);
    engine.load(QUrl("qrc:/Software/dashboard/Main.qml"));
    if (engine.rootObjects().isEmpty())
        return 1;
    if (auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().first()))
        window->setIcon(icon);
    return app.exec();
}
