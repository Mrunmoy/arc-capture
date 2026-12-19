#include "../simulator/Camera.hpp"
#include "CloudView.hpp"
#include "Studio.hpp"
#include <QDir>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickImageProvider>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QStandardPaths>

class CameraProvider : public QQuickImageProvider
{
  public:
    CameraProvider() : QQuickImageProvider(Image) {}
    QImage requestImage(const QString& id, QSize* size, const QSize&) override
    {
        auto frame = arc::render(id.toDouble() * 2 * std::numbers::pi);
        if (size)
            *size = frame.size();
        return frame;
    }
};

int main(int argc, char** argv)
{
    QGuiApplication app(argc, argv);
    app.setApplicationName("Arc Capture");
    QQuickStyle::setStyle("Basic");
    qmlRegisterType<CloudView>("Arc", 1, 0, "CloudView");
    auto root = qEnvironmentVariable(
        "ARC_DATA",
        QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation) + "/scans");
    Studio studio(root);
    const auto args = app.arguments();
    if (args.contains("--trial"))
    {
        if (args.last().startsWith("--"))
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
        studio.importFolder(QUrl::fromLocalFile(QDir(args.last()).absolutePath()));
        return app.exec();
    }
    QQmlApplicationEngine engine;
    engine.addImageProvider("camera", new CameraProvider);
    engine.rootContext()->setContextProperty("studio", &studio);
    engine.load(QUrl("qrc:/Software/dashboard/Main.qml"));
    if (engine.rootObjects().isEmpty())
        return 1;
    return app.exec();
}
