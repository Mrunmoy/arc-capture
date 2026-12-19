#include "Discovery.hpp"
#include <QNetworkDatagram>
#include <QtEndian>

namespace arc
{
namespace
{
const auto typeName = QByteArrayLiteral("\x0c_arc-scanner\x04_tcp\x05local\0");
const QHostAddress group("224.0.0.251");
constexpr quint16 port = 5353;
constexpr int ptr = 12, txt = 16, srv = 33;

struct Record
{
    QByteArray key, instance;
    QString host;
    quint16 kind = 0, servicePort = 0;
    quint32 ttl = 0;
    QVariantMap data;
};

// Keep length-prefixed labels so a dot in a Bonjour display name is unambiguous.
QByteArray nameAt(const QByteArray& packet, int& pos)
{
    QByteArray result;
    int cursor = pos;
    bool jumped = false;
    for (int depth = 0; depth < 128 && cursor < packet.size(); ++depth)
    {
        int size = quint8(packet.at(cursor++));
        if ((size & 192) == 192)
        {
            if (cursor >= packet.size())
                return {};
            int target = ((size & 63) << 8) | quint8(packet.at(cursor++));
            if (target >= cursor - 2)
                return {};
            if (!jumped)
                pos = cursor;
            jumped = true;
            cursor = target;
            continue;
        }
        if (size > 63 || cursor + size > packet.size() || result.size() + size > 254)
            return {};
        result.append(packet.constData() + cursor - 1, size + 1);
        cursor += size;
        if (!size)
        {
            if (!jumped)
                pos = cursor;
            return result;
        }
    }
    return {};
}
QString clean(QByteArray value)
{
    QString s = QString::fromUtf8(value).simplified().left(96);
    for (auto ch : s)
        if (!ch.isPrint())
            return {};
    return s;
}
QList<Record> parse(const QByteArray& p)
{
    auto u16 = [&](int i) { return qFromBigEndian<quint16>(p.constData() + i); };
    if (p.size() < 12 || p.size() > 9000 || (u16(2) & 0xf80f) != 0x8000)
        return {};
    int pos = 12;
    for (int i = 0; i < u16(4); ++i)
    {
        if (nameAt(p, pos).isEmpty() || pos + 4 > p.size())
            return {};
        pos += 4;
    }
    QList<Record> records;
    const int count = u16(6) + u16(8) + u16(10);
    for (int i = 0; i < count; ++i)
    {
        auto owner = nameAt(p, pos);
        if (owner.isEmpty() || pos + 10 > p.size())
            return {};
        Record r;
        r.kind = u16(pos);
        bool internet = (u16(pos + 2) & 0x7fff) == 1;
        r.ttl = qFromBigEndian<quint32>(p.constData() + pos + 4);
        int end = pos + 10 + u16(pos + 8);
        pos += 10;
        if (end > p.size())
            return {};
        int cursor = pos;
        pos = end;
        if (!internet)
            continue;
        if (r.kind == ptr && owner.toLower() == typeName)
        {
            owner = nameAt(p, cursor);
            if (cursor != end)
                return {};
        }
        else if (r.kind != srv && r.kind != txt)
            continue;
        if (owner.isEmpty() || owner.mid(1 + quint8(owner[0])).toLower() != typeName)
            continue;
        r.instance = owner;
        r.key = owner.toLower();
        if (r.kind == srv)
        {
            if (cursor + 6 >= end)
                return {};
            r.servicePort = u16(cursor + 4);
            cursor += 6;
            auto host = nameAt(p, cursor);
            if (host.isEmpty() || cursor != end)
                return {};
            QStringList labels;
            for (int j = 0; host.at(j); j += 1 + quint8(host.at(j)))
                labels << clean(host.mid(j + 1, quint8(host.at(j))));
            r.host = labels.join('.');
        }
        else if (r.kind == txt)
        {
            while (cursor < end)
            {
                int n = quint8(p.at(cursor++));
                if (cursor + n > end)
                    return {};
                auto field = p.mid(cursor, n);
                cursor += n;
                int split = field.indexOf('=');
                if (split > 0)
                    r.data.insert(QString::fromLatin1(field.left(split).toLower()),
                                  clean(field.mid(split + 1)));
            }
        }
        records << r;
    }
    return records;
}
QByteArray question(const QByteArray& name, int kind)
{
    return QByteArray::fromHex("000000000001000000000000") + name + char(0) + char(kind) + char(0) +
           char(1);
}
} // namespace
void Discovery::receive(const QByteArray& packet, qint64 now)
{
    auto records = parse(packet);
    if (records.isEmpty())
        return;
    for (const auto& r : records)
    {
        if (!services.contains(r.key) && (services.size() >= 128 || !r.ttl))
            continue;
        auto& s = services[r.key];
        const auto deadline = now + 1000LL * qMin<quint32>(r.ttl, 120);
        if (r.kind == ptr)
        {
            if (r.ttl && s.ptr <= now && (s.txt <= now || s.srv <= now))
                nextBrowse = qMin(nextBrowse, now + 250);
            s.ptr = deadline;
            s.name = clean(r.instance.mid(1, quint8(r.instance[0])));
        }
        else if (r.kind == srv)
        {
            s.srv = deadline;
            s.host = r.host;
            s.port = r.servicePort;
        }
        else
        {
            s.txt = deadline;
            s.metadata = r.data;
        }
    }
    expire(now);
}
void Discovery::expire(qint64 now)
{
    services.removeIf(
        [now](auto it)
        { return qMax(it.value().ptr, qMax(it.value().srv, it.value().txt)) <= now; });
    QVariantList result;
    QSet<QString> ids;
    for (const auto& s : std::as_const(services))
    {
        if (s.ptr <= now || s.srv <= now || s.txt <= now || s.name.isEmpty() || !s.port ||
            s.host.isEmpty())
            continue;
        auto field = [&](QString key) { return s.metadata.value(key).toString(); };
        const auto id = field("id");
        if (field("v") != "1" || id.isEmpty() || ids.contains(id))
            continue;
        ids.insert(id);
        result << QVariantMap{{"id", "net:" + id},
                              {"name", s.name},
                              {"camera", field("camera")},
                              {"firmware", field("fw")},
                              {"capabilities", field("caps").split(',', Qt::SkipEmptyParts)},
                              {"demo", false},
                              {"host", s.host},
                              {"port", s.port}};
    }
    if (demos)
    {
        auto add = [&](QString name, QString model, QString version, QStringList caps)
        {
            result << QVariantMap{{"id", "demo:" + name}, {"name", name},         {"camera", model},
                                  {"firmware", version},  {"capabilities", caps}, {"demo", true}};
        };
        add("Studio", "iPhone 15 Pro", "1.4.0", {"preview", "focus", "capture", "mesh"});
        add("Workbench", "Galaxy S24 Ultra", "1.3.2", {"preview", "focus", "capture"});
        add("Mini", "Raspberry Pi Camera 3", "1.1.0", {"preview", "focus", "capture"});
    }
    if (result != visible)
    {
        visible = result;
        emit changed();
    }
}
void Discovery::setDemos(bool enabled)
{
    if (demos == enabled)
        return;
    demos = enabled;
    expire(elapsed.isValid() ? elapsed.elapsed() : 0);
}
void Discovery::start()
{
    if (elapsed.isValid())
        return;
    elapsed.start();
    connect(&socket, &QUdpSocket::readyRead, this, &Discovery::drain);
    connect(&clock, &QTimer::timeout, this,
            [this]
            {
                auto now = elapsed.elapsed();
                expire(now);
                if (now >= nextBrowse)
                    browse();
            });
    clock.start(1000);
    browse();
}
void Discovery::browse()
{
    auto now = elapsed.elapsed();
    nextBrowse = now + (now < 2000 ? 1000 : 10000);
    QList<QNetworkInterface> active;
    if (socket.state() == QAbstractSocket::BoundState ||
        socket.bind(QHostAddress::AnyIPv4, port,
                    QUdpSocket::ShareAddress | QUdpSocket::ReuseAddressHint))
    {
        socket.setSocketOption(QAbstractSocket::MulticastTtlOption, 255);
        for (const auto& iface : QNetworkInterface::allInterfaces())
        {
            auto flags = iface.flags();
            if (!flags.testFlag(QNetworkInterface::IsRunning) ||
                !flags.testFlag(QNetworkInterface::CanMulticast) ||
                flags.testFlag(QNetworkInterface::IsLoopBack))
                continue;
            bool joined = false;
            for (const auto& old : std::as_const(interfaces))
                if (old.index() == iface.index())
                    joined = true;
            if (!joined && !socket.joinMulticastGroup(group, iface))
                continue;
            socket.setMulticastInterface(iface);
            if (socket.writeDatagram(question(typeName, ptr), group, port) < 0)
            {
                socket.leaveMulticastGroup(group, iface);
                continue;
            }
            active << iface;
            for (auto it = services.cbegin(); it != services.cend(); ++it)
            {
                if (it->ptr <= now)
                    continue;
                if (it->srv <= now)
                    socket.writeDatagram(question(it.key(), srv), group, port);
                if (it->txt <= now)
                    socket.writeDatagram(question(it.key(), txt), group, port);
            }
        }
    }
    interfaces = active;
    QString error =
        active.isEmpty()
            ? QStringLiteral(
                  "Local discovery unavailable. Check your network and multicast access.")
            : QString();
    if (issue != error)
    {
        issue = error;
        emit changed();
    }
}
void Discovery::drain()
{
    for (int n = 0; n < 32 && socket.hasPendingDatagrams(); ++n)
    {
        auto d = socket.receiveDatagram(9001);
        if (d.senderPort() == port)
            receive(d.data(), elapsed.elapsed());
    }
    if (socket.hasPendingDatagrams())
        QTimer::singleShot(0, this, &Discovery::drain);
}
} // namespace arc
