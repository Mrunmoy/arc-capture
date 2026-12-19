#include "tabletop.hpp"
#include <QFile>
#include <QHash>
#include <QTemporaryFile>
#include <QtEndian>
#include <algorithm>
#include <cmath>
#include <random>
#include <utility>
#include <vector>

namespace
{
struct Vec
{
    double x, y, z;
    Vec operator-(Vec b) const
    {
        return {x - b.x, y - b.y, z - b.z};
    }
    Vec operator+(Vec b) const
    {
        return {x + b.x, y + b.y, z + b.z};
    }
    Vec operator*(double b) const
    {
        return {x * b, y * b, z * b};
    }
    double dot(Vec b) const
    {
        return x * b.x + y * b.y + z * b.z;
    }
    Vec cross(Vec b) const
    {
        return {y * b.z - z * b.y, z * b.x - x * b.z, x * b.y - y * b.x};
    }
    double norm() const
    {
        return std::sqrt(dot(*this));
    }
};

struct Cloud
{
    int stride = 0;
    int count = 0;
    QByteArray properties;
    QByteArray bytes;
    const char* record(int i) const
    {
        return bytes.constData() + i * stride;
    }
    Vec at(int i) const
    {
        const char* p = record(i);
        return {qFromLittleEndian<float>(p), qFromLittleEndian<float>(p + 4),
                qFromLittleEndian<float>(p + 8)};
    }
    bool read(QFile& file)
    {
        if (!file.open(QIODevice::ReadOnly) || file.readLine(128).trimmed() != "ply" ||
            file.readLine(128).simplified() != "format binary_little_endian 1.0")
            return false;
        bool end = false;
        while (!file.atEnd() && file.pos() < 65536)
        {
            auto row = file.readLine(1024).simplified();
            if (row == "end_header")
            {
                end = true;
                break;
            }
            if (row.startsWith("comment ") || row.startsWith("obj_info "))
                continue;
            if (!count && row.startsWith("element vertex "))
            {
                count = row.mid(15).toInt();
                if (count <= 0 || count > 15000000)
                    return false;
            }
            else if (count && row.startsWith("property "))
                properties += row + '\n';
            else
                return false;
        }
        if (!end || count <= 0)
            return false;
        const QByteArray xyz = "property float x\nproperty float y\nproperty float z\n";
        const QByteArray normals = "property float nx\nproperty float ny\nproperty float nz\n";
        const QByteArray rgb = "property uchar red\nproperty uchar green\nproperty uchar blue\n";
        if (properties == xyz + normals + rgb)
            stride = 27;
        else if (properties == xyz + rgb)
            stride = 15;
        else
            return false;
        const int size = count * stride;
        if (file.size() - file.pos() != size)
            return false;
        bytes = file.read(size);
        return bytes.size() == size;
    }
};

struct Plane
{
    Vec origin{}, normal{};
    double radius = 0;
    double distance(Vec v) const
    {
        return normal.dot(v - origin);
    }
};

// Fit in reconstruction units. Ignore tails of the distribution to avoid distant noise.
bool findTable(const Cloud& cloud, Plane& plane, const std::atomic_bool& cancelled)
{
    constexpr size_t limit = 8192;
    std::vector<Vec> sample;
    std::mt19937 rng(20261219);
    for (int i = 0; i < cloud.count; ++i)
    {
        if (cancelled)
            return false;
        const Vec v = cloud.at(i);
        if (!std::isfinite(v.dot(v)))
            return false;
        if (sample.size() < limit)
            sample.push_back(v);
        else if (auto j = rng() % (i + 1); j < limit)
            sample[j] = v;
    }
    if (sample.size() < 100)
        return false;
    std::vector<double> values(sample.size());
    auto quantile = [&](auto key, size_t i)
    {
        std::transform(sample.begin(), sample.end(), values.begin(), key);
        std::nth_element(values.begin(), values.begin() + i, values.end());
        return values[i];
    };
    const size_t half = sample.size() / 2;
    const Vec mid{quantile([](Vec p) { return p.x; }, half),
                  quantile([](Vec p) { return p.y; }, half),
                  quantile([](Vec p) { return p.z; }, half)};
    plane.radius = quantile([&](Vec p) { return (p - mid).norm(); }, sample.size() * 9 / 10);
    if (plane.radius <= 0)
        return false;
    const double epsilon = plane.radius * .008;
    size_t best = 0;
    auto random = [&] { return sample[rng() % sample.size()]; };
    for (int trial = 0; trial < 800; ++trial)
    {
        if (cancelled)
            return false;
        const Vec a = random(), b = random(), c = random();
        auto n = (b - a).cross(c - a);
        if (n.norm() < epsilon * plane.radius)
            continue;
        n = n * (1 / n.norm());
        size_t score = 0;
        for (auto v : sample)
            if (std::abs(n.dot(v - a)) < epsilon)
                ++score;
        if (score > best)
        {
            best = score;
            plane.origin = a;
            plane.normal = n;
        }
    }
    if (best * 5 < sample.size())
        return false;
    // Least-squares refinement in the tangent basis. Reject lines and narrow strips.
    Vec mean{};
    for (auto p : sample)
        if (std::abs(plane.distance(p)) < epsilon)
            mean = mean + p;
    mean = mean * (1. / best);
    Vec u = plane.normal.cross(std::abs(plane.normal.x) < .8 ? Vec{1, 0, 0} : Vec{0, 1, 0});
    u = u * (1 / u.norm());
    const auto v = plane.normal.cross(u);
    double xx = 0, yy = 0, xy = 0, xz = 0, yz = 0;
    for (auto p : sample)
        if (std::abs(plane.distance(p)) < epsilon)
        {
            const auto d = p - mean;
            const double x = u.dot(d), y = v.dot(d), z = plane.normal.dot(d);
            xx += x * x;
            yy += y * y;
            xy += x * y;
            xz += x * z;
            yz += y * z;
        }
    const double det = xx * yy - xy * xy;
    if (det <= best * (xx + yy) * epsilon * epsilon * 16)
        return false;
    auto n = plane.normal - u * ((xz * yy - yz * xy) / det) - v * ((yz * xx - xz * xy) / det);
    plane.origin = mean;
    plane.normal = n * (1 / n.norm());
    int above = 0, below = 0;
    for (auto p : sample)
    {
        const double d = plane.distance(p);
        if (d > 2 * epsilon)
            ++above;
        if (d < -2 * epsilon)
            ++below;
    }
    if (above < below)
    {
        std::swap(above, below);
        plane.normal = plane.normal * (-1);
    }
    return above >= 20 && above >= 4 * below;
}

// Connected components in a sparse grid. The bounding sphere leaves a wide margin
// around the robust scene radius. A halo around the occupied cells prevents key aliasing.
constexpr int pitch = 1024;
int cell(Vec p, const Plane& plane)
{
    const auto unit = (p - plane.origin) * (1 / plane.radius);
    if (plane.normal.dot(unit) <= .012 || unit.dot(unit) > 16)
        return -1;
    const auto index = [](double x) { return 512 + int(std::floor(x / .035)); };
    return index(unit.x) + pitch * (index(unit.y) + pitch * index(unit.z));
}

struct Bin
{
    int size = 0;
    int label = 0;
};

int largestComponent(QHash<int, Bin>& bins, const std::atomic_bool& cancelled)
{
    int best = 0, largest = 0, total = 0, label = 0;
    std::vector<int> todo;
    for (auto it = bins.begin(); it != bins.end(); ++it)
    {
        if (it->label)
            continue;
        it->label = ++label;
        todo.push_back(it.key());
        int size = 0;
        while (!todo.empty())
        {
            if (cancelled)
                return 0;
            const int key = todo.back();
            todo.pop_back();
            size += bins.value(key).size;
            for (int z = -1; z <= 1; ++z)
                for (int y = -1; y <= 1; ++y)
                    for (int x = -1; x <= 1; ++x)
                    {
                        auto next = bins.find(key + x + pitch * (y + pitch * z));
                        if (next != bins.end() && !next->label)
                        {
                            next->label = label;
                            todo.push_back(next.key());
                        }
                    }
        }
        total += size;
        if (size > largest)
        {
            best = label;
            largest = size;
        }
    }
    return largest >= 30 && largest * 2 > total ? best : 0;
}
} // namespace

QString arc::isolateTabletop(const QString& densePath, const QString& outputPath,
                             const std::atomic_bool& cancelled)
{
    const QString stopped = "Isolation cancelled";
    if (cancelled)
        return stopped;
    if (QFile::exists(outputPath))
        return "Output file already exists";
    QFile file(densePath);
    Cloud cloud;
    if (!cloud.read(file))
        return "Expected a complete COLMAP binary point cloud with up to 15 million vertices";
    Plane plane;
    if (!findTable(cloud, plane, cancelled))
        return cancelled ? stopped
                         : QString("Cannot confidently separate the table from the object");
    QHash<int, Bin> bins;
    for (int i = 0; i < cloud.count; ++i)
    {
        if (cancelled)
            return stopped;
        const auto key = cell(cloud.at(i), plane);
        if (key >= 0)
            ++bins[key].size;
        if (bins.size() > 500000)
            return "Too many isolated cells to identify one object";
    }
    const int selected = largestComponent(bins, cancelled);
    if (cancelled)
        return stopped;
    if (!selected)
        return "No single connected object found above the table";
    int kept = 0;
    for (const auto& bin : std::as_const(bins))
        if (bin.label == selected)
            kept += bin.size;

    // Publish only after the entire result has been flushed. rename refuses replacement.
    QTemporaryFile out(outputPath + ".XXXXXX");
    const QByteArray header = "ply\nformat binary_little_endian 1.0\nelement vertex " +
                              QByteArray::number(kept) + '\n' + cloud.properties + "end_header\n";
    if (!out.open() || out.write(header) != header.size())
        return "Cannot create object file";
    for (int i = 0; i < cloud.count; ++i)
    {
        if (cancelled)
            return stopped;
        if (bins.value(cell(cloud.at(i), plane)).label == selected &&
            out.write(cloud.record(i), cloud.stride) != cloud.stride)
            return "Cannot write object file";
    }
    if (cancelled)
        return stopped;
    if (!out.flush() || !out.rename(outputPath))
        return "Cannot publish object file";
    out.setAutoRemove(false);
    return {};
}
