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
#include <QTemporaryDir>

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
    QTemporaryDir smoke;
    bool testing = app.arguments().contains("--smoke");
    if (testing && !smoke.isValid())
        return 3;
    Studio studio(testing ? smoke.path() : root);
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
    auto window = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
    if (testing)
    {
        QTimer::singleShot(10000, &app, [&] { app.exit(5); });
        QObject::connect(
            &studio, &Studio::changed, &app,
            [&]
            {
                const auto state = studio.state();
                if (state == "Preview")
                {
                    QTimer::singleShot(160, &app,
                                       [&]
                                       {
                                           window->grabWindow().save("preview.png");
                                           studio.focus(.5, .5);
                                           studio.start(6);
                                       });
                }
                if (state == "Moving" && studio.saved() == 2)
                    studio.stop();
                if (state == "Stopped")
                {
                    QTimer::singleShot(
                        200, &app,
                        [&]
                        {
                            window->grabWindow().save("stopped.png");
                            const auto name = studio.property("session").toString();
                            studio.simulate();
                            studio.openSession(name);
                            app.exit(studio.saved() == 2 && studio.state() == "Reviewing" ? 0 : 4);
                        });
                }
            });
    }
    return app.exec();
}
