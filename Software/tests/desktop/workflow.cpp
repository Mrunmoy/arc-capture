#include "../../dashboard/CameraProvider.hpp"
#include "../../dashboard/CloudView.hpp"
#include "../../dashboard/Studio.hpp"
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QTemporaryDir>
#include <QTest>

class Workflow : public QObject
{
    Q_OBJECT
  private slots:
    void initTestCase()
    {
        QQuickStyle::setStyle("Basic");
        qmlRegisterType<CloudView>("Arc", 1, 0, "CloudView");
    }
    void scanAndReopen()
    {
        QTemporaryDir temp;
        QVERIFY(temp.isValid());
        Studio studio(temp.path());
        QVERIFY(studio.preview().isEmpty());
        QQmlApplicationEngine engine;
        engine.addImageProvider("camera", new CameraProvider);
        engine.rootContext()->setContextProperty("studio", &studio);
        engine.load(QUrl("qrc:/Software/dashboard/Main.qml"));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
        QVERIFY(window);
        auto* preview = window->findChild<QQuickItem*>("cameraPreview");
        auto* button = window->findChild<QQuickItem*>("captureButton");
        QVERIFY(preview && button);
        auto click = [&](QQuickItem* item)
        {
            QTest::mouseClick(window, Qt::LeftButton, {},
                              item->mapToScene(item->boundingRect().center()).toPoint());
        };
        QTRY_COMPARE(studio.state(), "Preview");
        QTRY_COMPARE(preview->property("status").toInt(), 1);
        QVERIFY(!button->isEnabled());
        window->grabWindow().save("preview.png");
        click(preview);
        QTRY_COMPARE(studio.state(), "Ready");
        click(button);
        QTRY_COMPARE(studio.state(), "Moving");
        QTRY_COMPARE(studio.saved(), 2);
        click(button);
        QTRY_COMPARE(studio.state(), "Stopped");
        const int saved = studio.saved();
        QVERIFY(saved >= 2 && saved <= 3);
        const auto name = studio.property("session").toString();
        QTest::qWait(200);
        window->grabWindow().save("stopped.png");
        studio.simulate();
        studio.openSession(name);
        QCOMPARE(studio.saved(), saved);
        QCOMPARE(studio.state(), "Reviewing");
        for (const auto& url : studio.urls())
            QVERIFY(!QImage(url.toLocalFile()).isNull());
        window->resize(1000, 760);
        QTest::qWait(200);
        window->grabWindow().save("compact.png");
    }
    void folder()
    {
        QTemporaryDir temp;
        QVERIFY(temp.isValid());
        Studio studio(temp.path() + "/sessions");
        auto source = QUrl::fromLocalFile(temp.path());
        studio.importFolder(source);
        QTRY_COMPARE(studio.state(), "Reviewing");
        QCOMPARE(studio.sessions().size(), 0);
        auto frame = arc::render(0);
        QVERIFY(frame.save(temp.path() + "/one.JPG"));
        QVERIFY(frame.save(temp.path() + "/two.png"));
        QFile bad(temp.path() + "/broken.jpg");
        QVERIFY(bad.open(QIODevice::WriteOnly));
        bad.write("test");
        bad.close();
        studio.importFolder(source);
        QTRY_COMPARE(studio.state(), "Reviewing");
        QCOMPARE(studio.saved(), 2);
        QVERIFY(studio.property("message").toString().contains("1 unreadable"));
        QVERIFY(QFile::exists(temp.path() + "/one.JPG"));
        studio.replay();
        QTRY_COMPARE(studio.state(), "Preview");
        QCOMPARE(studio.replayCount(), 2);
        studio.focus(.25, .5);
        studio.start(12);
        QTRY_COMPARE(studio.state(), "Complete");
        QCOMPARE(studio.saved(), 2);
        auto contents = [](QString filename)
        {
            QFile file(filename);
            if (!file.open(QIODevice::ReadOnly))
                return QByteArray();
            return file.readAll();
        };
        QCOMPARE(contents(studio.urls().last().toLocalFile()), contents(temp.path() + "/two.png"));
        studio.importFolder(source);
        studio.cancelJob();
        QTRY_COMPARE(studio.state(), "Reviewing");
        QVERIFY(!studio.cancelling());
    }
    void fullScan()
    {
        QTemporaryDir temp;
        Studio studio(temp.path());
        QTRY_COMPARE(studio.state(), "Preview");
        studio.focus(.5, .5);
        studio.start(2);
        QTRY_COMPARE(studio.state(), "Complete");
        QCOMPARE(studio.saved(), 2);
        studio.simulate();
        QTRY_COMPARE(studio.state(), "Preview");
        studio.focus(.5, .5);
        studio.start(2);
        studio.stop();
        QCOMPARE(studio.saved(), 0);
        QVERIFY(studio.preview().isEmpty());
        QCOMPARE(studio.sessions().size(), 1);
    }
};
QTEST_MAIN(Workflow)
#include "workflow.moc"
