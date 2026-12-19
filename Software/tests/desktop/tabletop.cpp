#include "../../server/processing/tabletop.hpp"
#include <QFile>
#include <QTemporaryDir>
#include <QtEndian>
#include <cstdio>

namespace
{
QByteArray record(float x, float y, float z, int tag)
{
    // Normal to the table is -Y in model coordinates.
    QByteArray bytes(27, '\0');
    const float values[] = {x, -z, y, 0.f, -1.f, 0.f};
    for (int i = 0; i < 6; ++i)
        qToLittleEndian<float>(values[i], bytes.data() + i * 4);
    bytes[24] = char(tag);
    bytes[25] = char(140);
    bytes[26] = char(255);
    return bytes;
}
QByteArray cloud(const QByteArray& points)
{
    return "ply\nformat binary_little_endian 1.0\nelement vertex " +
           QByteArray::number(points.size() / 27) +
           "\nproperty float x\nproperty float y\nproperty float z\nproperty float nx\nproperty "
           "float ny\nproperty float nz\nproperty uchar red\nproperty uchar green\nproperty uchar "
           "blue\nend_header\n" +
           points;
}
bool write(const QString& name, const QByteArray& data)
{
    QFile file(name);
    return file.open(QIODevice::WriteOnly) && file.write(data) == data.size();
}
QByteArray read(const QString& name)
{
    QFile file(name);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return file.readAll();
}
} // namespace
int main()
{
    QTemporaryDir tmp;
    if (!tmp.isValid())
        return 1;
    const auto input = tmp.filePath("dense.ply");
    const auto output = tmp.filePath("object.ply");
    QByteArray plane, object, below;
    for (int x = -40; x <= 40; ++x)
        for (int y = -40; y <= 40; ++y)
            plane += record(x, y, 0.01f * ((x + y) % 3), 1);
    for (int x = -10; x <= 10; ++x)
        for (int z = 2; z <= 40; ++z)
        {
            object += record(x, 10, z, 2);
            below += record(x, 10, -z, 3);
        }
    const auto original = cloud(plane + object + record(33, 34, 38, 4));
    if (!write(input, original))
        return 2;
    std::atomic_bool cancel = true;
    auto run = [&] { return arc::isolateTabletop(input, output, cancel); };
    if (run().isEmpty() || QFile::exists(output))
        return 3;
    cancel = false;
    if (arc::isolateTabletop(input, input, cancel).isEmpty() || read(input) != original)
        return 4;
    const auto error = run();
    if (!error.isEmpty())
    {
        std::fprintf(stderr, "%s\n", qPrintable(error));
        return 5;
    }
    if (read(output) != cloud(object) || read(input) != original)
        return 6;
    if (run().isEmpty() || read(output) != cloud(object))
        return 7;
    if (!QFile::remove(output))
        return 8;
    if (!write(input, cloud(plane)) || run().isEmpty())
        return 9;
    if (!write(input, cloud(plane + object + below)) || run().isEmpty())
        return 10;
    if (!write(input, original.chopped(1)) || run().isEmpty() || QFile::exists(output))
        return 11;
    if (!write(input, original) || !run().isEmpty() || read(output) != cloud(object))
        return 12;
    return 0;
}
