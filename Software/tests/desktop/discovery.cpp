#include "../../server/api/Discovery.hpp"
#include "announcement.hpp"
#include <QSignalSpy>
#include <QTest>

using fixture::announce;
class DiscoveryTest : public QObject
{
    Q_OBJECT
  private slots:
    void lifecycle()
    {
        arc::Discovery browser;
        QSignalSpy spy(&browser, &arc::Discovery::changed);
        QVERIFY(browser.devices().isEmpty());
        auto first = announce("Desk");
        browser.receive(first, 0);
        browser.receive(first, 100);
        QCOMPARE(spy.count(), 1);
        QCOMPARE(browser.devices().size(), 1);
        auto device = browser.devices().first().toMap();
        QCOMPARE(device.value("camera").toString(), "Test camera");
        QCOMPARE(device.value("firmware").toString(), "1.2");
        QVERIFY(device.value("capabilities").toStringList().contains("mesh"));
        QVERIFY(!device.value("demo").toBool());
        browser.receive(announce("Shelf"), 200);
        QCOMPARE(browser.devices().size(), 2);
        browser.receive(announce("Desk", 10, "New camera"), 300);
        QCOMPARE(browser.devices().first().toMap().value("camera").toString(), "New camera");
        browser.receive(announce("Shelf", 0), 400);
        QCOMPARE(browser.devices().size(), 1);
        browser.expire(10299);
        QCOMPARE(browser.devices().size(), 1);
        browser.expire(10300);
        QVERIFY(browser.devices().isEmpty());
    }
    void splitRecords()
    {
        arc::Discovery browser;
        auto message = announce("Desk");
        const auto instance = fixture::label("Desk") + QByteArray::fromHex("c00c");
        const auto srvStart = message.indexOf(instance + QByteArray::fromHex("0021"));
        QVERIFY(srvStart > 12);
        auto first = message.left(srvStart);
        first[7] = 1;
        browser.receive(first, 0);
        QVERIFY(browser.devices().isEmpty());
        // Keep the PTR as a question so the compression pointer still refers to the service name.
        auto rest = message.left(12 + 25 + 4) + message.mid(srvStart);
        rest[5] = 1;
        rest[7] = 2;
        browser.receive(rest, 1000);
        QCOMPARE(browser.devices().size(), 1);
        browser.expire(10000);
        QVERIFY(browser.devices().isEmpty());
        browser.receive(first, 10100);
        QCOMPARE(browser.devices().size(), 1);
        browser.expire(11000);
        QVERIFY(browser.devices().isEmpty());
    }
    void localMulticast()
    {
        if (!qEnvironmentVariableIsSet("ARC_TEST_MDNS"))
            QSKIP("Set ARC_TEST_MDNS=1 on a multicast-capable host");
        arc::Discovery browser;
        browser.start();
        QUdpSocket publisher;
        QVERIFY(publisher.bind(QHostAddress::AnyIPv4, 5353,
                               QUdpSocket::ShareAddress | QUdpSocket::ReuseAddressHint));
        publisher.setSocketOption(QAbstractSocket::MulticastLoopbackOption, 1);
        publisher.setSocketOption(QAbstractSocket::MulticastTtlOption, 0);
        auto send = [&](int ttl)
        {
            const auto message = announce("ArcFixture", ttl);
            QVERIFY(publisher.writeDatagram(message, QHostAddress("224.0.0.251"), 5353) ==
                    message.size());
        };
        auto present = [&]
        {
            for (const auto& device : browser.devices())
                if (device.toMap().value("id") == "net:ArcFixture")
                    return true;
            return false;
        };
        send(10);
        QTRY_VERIFY_WITH_TIMEOUT(present(), 3000);
        send(0);
        QTRY_VERIFY_WITH_TIMEOUT(!present(), 3000);
    }
    void incomplete()
    {
        arc::Discovery browser;
        auto packet = announce("Desk");
        for (int i = 0; i < packet.size(); ++i)
            browser.receive(packet.left(i), 0);
        QVERIFY(browser.devices().isEmpty());
        browser.receive(QByteArray::fromHex("000084000000000100000000c00c"), 0);
        browser.receive(packet.replace("_arc-scanner", "_xyz-scanner"), 0);
        QVERIFY(browser.devices().isEmpty());
    }
};
QTEST_GUILESS_MAIN(DiscoveryTest)
#include "discovery.moc"
