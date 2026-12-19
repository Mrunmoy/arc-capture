#pragma once
#include <QByteArray>

namespace fixture
{
inline QByteArray label(QByteArray value)
{
    return QByteArray(1, char(value.size())) + value;
}
inline QByteArray announce(QByteArray name, int ttl = 10, QByteArray camera = "Test camera")
{
    QByteArray packet = QByteArray::fromHex("000084000000000300000000");
    auto service = label("_arc-scanner") + label("_tcp") + label("local") + char(0);
    auto instance = label(name) + QByteArray::fromHex("c00c");
    auto record = [&](int type, QByteArray data)
    {
        packet += QByteArray::fromHex("00") + char(type) + QByteArray::fromHex("8001000000") +
                  char(ttl) + char(0) + char(data.size()) + data;
    };
    packet += service;
    record(12, instance);
    packet += instance;
    record(33, QByteArray::fromHex("000000001f90") + label("test") + label("local") + char(0));
    packet += instance;
    record(16, label("v=1") + label("id=" + name) + label("camera=" + camera) + label("fw=1.2") +
                   label("caps=preview,mesh"));
    return packet;
}
} // namespace fixture
