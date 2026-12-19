#include "../../dashboard/CameraProvider.hpp"
#include "../../dashboard/CloudView.hpp"
#include "../../dashboard/Studio.hpp"
#include "announcement.hpp"
#include <QIcon>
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
#ifdef Q_OS_WIN
    void taskbarIcon()
    {
        const QIcon icon(":/Software/dashboard/arc-capture.ico");
        for (const int size : {16, 20, 24, 32, 40, 48, 64, 96, 128, 256})
        {
            QVERIFY(icon.availableSizes().contains(QSize(size, size)));
            QVERIFY(!icon.pixmap(size).isNull());
        }
    }
#endif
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
        auto* icon = window->findChild<QQuickItem*>("brandIcon");
        QVERIFY(icon);
        QTRY_VERIFY(icon->property("sourceSize").toSize().width() > 0);
        auto* preview = window->findChild<QQuickItem*>("cameraPreview");
        auto* button = window->findChild<QQuickItem*>("captureButton");
        QVERIFY(preview && button);
        auto click = [&](QQuickItem* item)
        {
            QTest::mouseClick(window, Qt::LeftButton, {},
                              item->mapToScene(item->boundingRect().center()).toPoint());
        };
        QCOMPARE(studio.state(), "Discovering");
        auto* demo = window->findChild<QQuickItem*>("trySimulator");
        auto* open = window->findChild<QQuickItem*>("openPreview");
        auto* picker = window->findChild<QQuickItem*>("scannerPicker");
        QVERIFY(demo && open && picker);
        QTest::qWait(180);
        QVERIFY(window->grabWindow().save("discovery.png"));
        QVERIFY(!picker->isEnabled());
        // A network scanner can be inspected, but cannot start a simulated scan.
        auto* discovery = studio.discovery();
        discovery->receive(fixture::announce("Desk"), 0);
        QTRY_COMPARE(picker->property("count").toInt(), 1);
        window->setProperty("deviceId", "net:Desk");
        QTRY_COMPARE(picker->property("currentIndex").toInt(), 0);
        QVERIFY(!open->isVisible());
        discovery->receive(fixture::announce("Barn"), 20);
        QTRY_COMPARE(picker->property("currentIndex").toInt(), 1);
        QCOMPARE(window->property("deviceId").toString(), "net:Desk");
        discovery->receive(fixture::announce("Desk", 0), 30);
        QTRY_COMPARE(picker->property("currentIndex").toInt(), -1);
        QVERIFY(!open->isVisible());
        discovery->receive(fixture::announce("Desk"), 40);
        QTRY_COMPARE(picker->property("currentIndex").toInt(), 1);
        discovery->expire(11000);
        click(demo);
        QTRY_COMPARE(picker->property("count").toInt(), 3);
        QTRY_VERIFY(open->isVisible());
        QTest::qWait(160);
        QVERIFY(window->grabWindow().save("devices.png"));
        window->resize(1000, 680);
        QTest::qWait(140);
        click(picker);
        QTest::qWait(220);
        QVERIFY(window->grabWindow().save("picker.png"));
        QTest::keyClick(window, Qt::Key_Down);
        QTest::keyClick(window, Qt::Key_Return);
        QTRY_COMPARE(window->property("deviceId").toString(), "demo:Workbench");
        QTest::qWait(140);
        QVERIFY(window->grabWindow().save("workbench.png"));
        window->resize(1320, 840);
        QTest::qWait(120);
        click(open);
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
    void cancelRetryPreservesResult()
    {
        QTemporaryDir temp;
        QVERIFY(temp.isValid());
        const auto session = temp.filePath("Import-one");
        QDir dir(session);
        QVERIFY(dir.mkpath("images"));
        QVERIFY(dir.mkpath("run-1"));
        for (int i = 0; i < 3; ++i)
            QVERIFY(arc::render(i).save(dir.filePath("images/" + QString::number(i) + ".jpg")));
        auto write = [](const QString& path, QByteArray bytes)
        {
            QFile f(path);
            return f.open(QIODevice::WriteOnly) && f.write(bytes) == bytes.size();
        };
        QVERIFY(write(dir.filePath("run-1/dense.ply"), QByteArray(256, 'x')));
        QVERIFY(write(dir.filePath("run-1/summary.txt"), "Previous result"));
        QVERIFY(dir.mkpath("run-2"));
        QVERIFY(write(dir.filePath("run-2/sparse.ply"), QByteArray(256, 'y')));
        const auto env = qgetenv("ARC_COLMAP");
        qputenv("ARC_COLMAP", QCoreApplication::applicationFilePath().toUtf8());
        Studio studio(temp.path(),
                      [](const arc::Trial& trial)
                      {
                          for (int i = 0; i < 100 && !trial.cancelled; ++i)
                              QThread::msleep(10);
                          return QString("Cancelled");
                      });
        studio.openSession("Import-one");
        studio.align(false);
        qputenv("ARC_COLMAP", env);
        QCOMPARE(studio.state(), "Aligning");
        studio.cancelJob();
        QVERIFY(studio.cancelling());
        QTRY_COMPARE(studio.state(), "Reviewing");
        studio.openSession("Import-one");
        QCOMPARE(studio.property("cloud").toUrl().fileName(), "dense.ply");
        QCOMPARE(studio.property("message").toString(), "Previous result");
    }
    void geometry()
    {
        QTemporaryDir temp;
        CloudView view;
        auto path = temp.filePath("test.ply");
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("ply\nformat ascii 1.0\nelement vertex 3\nproperty float x\nproperty float "
                   "y\nproperty float z\nelement face 1\nproperty list uchar int "
                   "vertex_indices\nend_header\n0 0 0\n1 0 0\n0 1 0\n3 0 1 2\n");
        file.close();
        view.setSource(QUrl::fromLocalFile(path));
        QTRY_VERIFY(view.status().contains("1 faces"));
        view.setSource({});
        QVERIFY(file.resize(file.size() - 6));
        view.setSource(QUrl::fromLocalFile(path));
        QTRY_VERIFY(view.status().contains("Cannot read"));
        view.setSource({});
        QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
        file.write("ply\nformat binary_little_endian 1.0\nelement vertex 3\nproperty float "
                   "x\nproperty float y\nproperty float z\nelement face 1\nproperty list int int "
                   "vertex_indices\nend_header\n");
        QDataStream stream(&file);
        stream.setByteOrder(QDataStream::LittleEndian);
        stream.setFloatingPointPrecision(QDataStream::SinglePrecision);
        stream << 0.f << 0.f << 0.f << 1.f << 0.f << 0.f << 0.f << 1.f << 0.f << qint32(3)
               << qint32(0) << qint32(1) << qint32(2);
        file.close();
        view.setSource(QUrl::fromLocalFile(path));
        QTRY_VERIFY(view.status().contains("1 faces"));
    }
    void inspectReconstruction()
    {
        auto dir = qEnvironmentVariable("ARC_REVIEW_SESSION");
        if (dir.isEmpty())
            QSKIP("Set ARC_REVIEW_SESSION to inspect a local dataset");
        Studio studio(QFileInfo(dir).absolutePath());
        studio.openSession(QFileInfo(dir).fileName());
        QVERIFY(studio.saved() >= 3);
        QQmlApplicationEngine engine;
        engine.addImageProvider("camera", new CameraProvider);
        engine.rootContext()->setContextProperty("studio", &studio);
        engine.load(QUrl("qrc:/Software/dashboard/Main.qml"));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
        QVERIFY(window);
        QTest::qWait(700);
        QVERIFY(window->grabWindow().save("photos.png"));
        window->setProperty("modelView", true);
        auto capture = [&](const QString& output, bool faces)
        {
            auto* view = window->findChild<CloudView*>();
            if (!view)
                return false;
            QElapsedTimer timer;
            timer.start();
            while (view->status().startsWith("Loading") && timer.elapsed() < 20000)
                QTest::qWait(40);
            QTest::qWait(400);
            qInfo() << output << view->status();
            return view->status().contains(faces ? "faces" : "vertices") &&
                   window->grabWindow().save(output);
        };
        QVERIFY(capture("points.png", false));
        if (!studio.property("mesh").toUrl().isEmpty())
        {
            window->setProperty("meshView", true);
            QVERIFY(capture("surface.png", true));
        }
        if (qEnvironmentVariableIsSet("ARC_TEST_ISOLATE"))
        {
            studio.isolate();
            QTRY_COMPARE_WITH_TIMEOUT(studio.state(), "Reviewing", 120000);
            qInfo() << studio.property("message");
            QVERIFY(!studio.property("objectMesh").toUrl().isEmpty());
        }
        if (!studio.property("objectMesh").toUrl().isEmpty())
        {
            window->setProperty("meshView", true);
            window->setProperty("modelView", true);
            window->setProperty("objectView", true);
            QVERIFY(capture("object.png", true));
        }
    }
    void fullScan()
    {
        QTemporaryDir temp;
        Studio studio(temp.path());
        studio.simulate();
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
