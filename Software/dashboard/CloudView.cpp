#include "CloudView.hpp"
#include <QFile>
#include <QFutureWatcher>
#include <QMouseEvent>
#include <QPainter>
#include <QVector3D>
#include <QtConcurrentRun>
#include <QtEndian>
#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

struct CloudData
{
    struct Point
    {
        QVector3D position;
        QRgb color;
    };
    struct Triangle
    {
        quint32 indices[3];
    };
    QList<Triangle> triangles;
    QList<Point> points;
    QString status;
};

namespace
{
struct Field
{
    QByteArray type;
    int offset;
    int component;
};

int bytes(const QByteArray& type)
{
    if (type == "uchar" || type == "uint8" || type == "char" || type == "int8")
        return 1;
    if (type == "ushort" || type == "uint16" || type == "short" || type == "int16")
        return 2;
    if (type == "float" || type == "float32" || type == "int" || type == "uint" ||
        type == "int32" || type == "uint32")
        return 4;
    if (type == "double" || type == "float64")
        return 8;
    return 0;
}

double binaryValue(const char* data, const QByteArray& type)
{
    if (type == "float" || type == "float32")
        return qFromLittleEndian<float>(data);
    if (type == "double" || type == "float64")
        return qFromLittleEndian<double>(data);
    if (type == "char" || type == "int8")
        return qFromLittleEndian<qint8>(data);
    if (type == "short" || type == "int16")
        return qFromLittleEndian<qint16>(data);
    if (type == "int" || type == "int32")
        return qFromLittleEndian<qint32>(data);
    if (bytes(type) == 1)
        return qFromLittleEndian<quint8>(data);
    if (bytes(type) == 2)
        return qFromLittleEndian<quint16>(data);
    return qFromLittleEndian<quint32>(data);
}

bool readPoints(QFile& file, CloudData& data, qint64& count, const std::weak_ptr<int>& request)
{
    if (file.readLine(128).trimmed() != "ply")
        return false;
    bool ascii = false, format = false, header = false;
    int stride = 0;
    QList<Field> fields;
    const QList<QByteArray> names = {"x", "y", "z", "red", "green", "blue"};
    int seen = 0;
    bool normalizedRgb = true;
    QList<QRgb> scaled;

    while (!file.atEnd() && file.pos() < 65536)
    {
        const auto line = file.readLine(4096).simplified().split(' ');
        if (line[0] == "comment" || line[0] == "obj_info")
            continue;
        if (line[0] == "format" && line.size() == 3)
        {
            ascii = line[1] == "ascii";
            format = ascii || line[1] == "binary_little_endian";
        }
        else if (line[0] == "element" && line.size() == 3)
        {
            if (line[1] != "vertex")
                break;
            count = line[2].toLongLong();
            header = true;
            break;
        }
        else if (line[0] == "end_header")
            break;
    }
    if (!header || !format || count <= 0 || count > 100000000)
        return false;
    auto& points = data.points;
    qint64 faces = 0;
    bool faceList = false;
    int countBytes = 1;
    bool inVertex = true;
    header = false;
    while (!file.atEnd() && file.pos() < 65536)
    {
        const auto line = file.readLine(4096).simplified().split(' ');
        if (line[0] == "end_header")
        {
            header = true;
            break;
        }
        if (line[0] == "element")
        {
            if (!inVertex || line.size() != 3 || line[1] != "face")
                return false;
            bool ok = false;
            faces = line[2].toLongLong(&ok);
            if (!ok || faces < 0 || faces > 6000000 || (faces && count > 3000000))
                return false;
            inVertex = false;
        }
        if (line[0] != "property")
            continue;
        if (!inVertex)
        {
            if (faceList || line.size() != 5 || line[1] != "list" ||
                !(line[2] == "uchar" || line[2] == "char" || line[2] == "uint8" ||
                  line[2] == "int8" || line[2] == "int" || line[2] == "int32" ||
                  line[2] == "uint" || line[2] == "uint32") ||
                !(line[3] == "int" || line[3] == "int32" || line[3] == "uint" ||
                  line[3] == "uint32") ||
                !(line[4] == "vertex_indices" || line[4] == "vertex_index"))
                return false;
            countBytes = bytes(line[2]);
            faceList = true;
            continue;
        }
        if (line.size() != 3 || !bytes(line[1]) || stride >= 1024)
            return false;
        const int index = names.indexOf(line[2]);
        if (index >= 0)
        {
            if (seen & (1 << index))
                return false;
            seen |= 1 << index;
            if (index >= 3 && !(line[1].startsWith("float") || line[1] == "double"))
                normalizedRgb = false;
        }
        fields.push_back({line[1], stride, index});
        stride += bytes(line[1]);
    }
    if (!header || (seen & 7) != 7 || (faces && !faceList))
        return false;
    normalizedRgb &= (seen & 56) == 56;
    const qint64 start = file.pos();
    if (!ascii && file.size() - start < count * stride + faces * (12 + countBytes))
        return false;
    // Sample at a fixed stride to bound CPU and memory during orbit.
    const qint64 step = faces ? 1 : (count + 149999) / 150000;
    points.reserve((count + step - 1) / step);
    for (qint64 i = 0; i < count; i += step)
    {
        if (request.expired())
            return false;
        QList<QByteArray> row;
        QByteArray raw;
        if (ascii)
        {
            const auto line = file.readLine(8192);
            if (line.isEmpty() || line.size() >= 8191)
                return false;
            row = line.simplified().split(' ');
            if (row.size() != fields.size())
                return false;
            for (qint64 skip = 1; skip < step && i + skip < count; ++skip)
            {
                const auto skipped = file.readLine(8192);
                if (request.expired() || skipped.size() >= 8191 ||
                    skipped.simplified().split(' ').size() != fields.size())
                    return false;
            }
        }
        else
        {
            if (step > 1 && !file.seek(start + i * stride))
                return false;
            raw = file.read(stride);
            if (raw.size() != stride)
                return false;
        }
        double component[6] = {0, 0, 0, 119, 208, 183};
        for (int j = 0; j < fields.size(); ++j)
        {
            const auto& field = fields[j];
            if (field.component < 0)
                continue;
            bool ok = true;
            const double value = ascii ? row[j].toDouble(&ok)
                                       : binaryValue(raw.constData() + field.offset, field.type);
            if (!ok || !std::isfinite(value) || std::abs(value) > 1e15)
                return false;
            component[field.component] = value;
        }
        // Floating-point colour channels occur in both 0..1 and 0..255 files.
        for (int j = 3; j < 6; ++j)
            normalizedRgb &= component[j] >= 0 && component[j] <= 1;
        if (normalizedRgb)
            scaled.append(qRgb(qRound(255 * component[3]), qRound(255 * component[4]),
                               qRound(255 * component[5])));
        auto color = [&](int j) { return static_cast<int>(std::clamp(component[j], 0., 255.)); };
        points.append(CloudData::Point{QVector3D(component[0], component[1], component[2]),
                                       qRgb(color(3), color(4), color(5))});
    }
    if (normalizedRgb)
        for (qsizetype i = 0; i < points.size(); ++i)
            points[i].color = scaled[i];
    // COLMAP Poisson writes a length byte and three 32-bit indices per triangle.
    data.triangles.reserve(faces);
    for (qint64 face = 0; face < faces; ++face)
    {
        if (request.expired())
            return false;
        CloudData::Triangle tri;
        if (ascii)
        {
            const auto row = file.readLine(512).simplified().split(' ');
            if (row.size() != 4 || row[0] != "3")
                return false;
            for (int j = 0; j < 3; ++j)
            {
                bool ok = false;
                tri.indices[j] = row[j + 1].toUInt(&ok);
                if (!ok)
                    return false;
            }
        }
        else
        {
            char row[16];
            const int length = 12 + countBytes;
            if (file.read(row, length) != length ||
                (countBytes == 4 ? qFromLittleEndian<quint32>(row) != 3 : row[0] != 3))
                return false;
            for (int j = 0; j < 3; ++j)
                tri.indices[j] = qFromLittleEndian<quint32>(row + countBytes + j * 4);
        }
        for (auto index : tri.indices)
            if (index >= count)
                return false;
        data.triangles.append(tri);
    }
    return !points.isEmpty();
}

std::shared_ptr<CloudData> load(const QString& path, const std::weak_ptr<int>& request)
{
    auto data = std::make_shared<CloudData>();
    auto& points = data->points;
    QFile file(path);
    qint64 count = 0;
    if (request.expired() || !file.open(QIODevice::ReadOnly) ||
        !readPoints(file, *data, count, request))
    {
        data = std::make_shared<CloudData>();
        data->status = "Cannot read PLY geometry";
        return data;
    }
    // Centre on the coordinate medians and fit 95% of the sample.
    QList<float> values(points.size());
    auto percentile = [&](qsizetype i)
    {
        std::nth_element(values.begin(), values.begin() + i, values.end());
        return values[i];
    };
    QVector3D center;
    for (int axis = 0; axis < 3; ++axis)
    {
        for (qsizetype i = 0; i < points.size(); ++i)
            values[i] = points[i].position[axis];
        center[axis] = percentile(points.size() / 2);
    }
    for (qsizetype i = 0; i < points.size(); ++i)
    {
        points[i].position -= center;
        values[i] = points[i].position.length();
    }
    const float radius = std::max(1e-12f, percentile(points.size() * 95 / 100));
    for (auto& point : points)
        point.position /= radius;
    data->status = QString("%1 vertices").arg(count);
    if (!data->triangles.isEmpty())
        data->status += QString(" · %1 faces").arg(data->triangles.size());
    if (points.size() != count)
        data->status += QString(" · %1 shown").arg(points.size());
    return data;
}

// Orthographic, double-sided flat shading. Coordinates include depth in pixel units.
bool shadeMesh(const CloudData& mesh, const QList<QVector3D>& projected, QImage& image,
               float* depth)
{
    const int w = image.width(), h = image.height();
    auto* pixels = reinterpret_cast<QRgb*>(image.bits());
    // Bound work for overlapping or malformed faces. Fall back to the vertex preview.
    qint64 budget = 60000000;
    for (const auto& face : mesh.triangles)
    {
        const auto& a = projected[face.indices[0]];
        const auto& b = projected[face.indices[1]];
        const auto& c = projected[face.indices[2]];
        const auto ab = b - a, ac = c - a;
        const auto normal = QVector3D::crossProduct(ab, ac);
        const float area = normal.z();
        if (!std::isfinite(area) || std::abs(area) < .00001f)
            continue;
        const int left = int(std::clamp(std::min({a.x(), b.x(), c.x()}), 0.f, float(w)));
        const int right = int(std::clamp(std::max({a.x(), b.x(), c.x()}), -1.f, float(w - 1)));
        const int top = int(std::clamp(std::min({a.y(), b.y(), c.y()}), 0.f, float(h)));
        const int bottom = int(std::clamp(std::max({a.y(), b.y(), c.y()}), -1.f, float(h - 1)));
        if (left > right || top > bottom)
            continue;
        budget -= qint64(right - left + 1) * (bottom - top + 1);
        if (budget < 0)
            return false;
        const auto n = normal.normalized();
        const float light =
            .37f + .76f * std::max(0.f, std::copysign(1.f, area) *
                                            (.37f * n.x() + .5f * n.y() + .78f * n.z()));
        const QRgb first = mesh.points[face.indices[0]].color,
                   second = mesh.points[face.indices[1]].color,
                   third = mesh.points[face.indices[2]].color;
        auto lit = [light](int sum) { return std::clamp(int((sum / 3.f + 9.f) * light), 0, 255); };
        const auto tint = qRgb(lit(qRed(first) + qRed(second) + qRed(third)),
                               lit(qGreen(first) + qGreen(second) + qGreen(third)),
                               lit(qBlue(first) + qBlue(second) + qBlue(third)));
        const float inv = 1.f / area;
        for (int y = top; y <= bottom; ++y)
        {
            const float dy = y + .5f - a.y();
            for (int x = left; x <= right; ++x)
            {
                const float dx = x + .5f - a.x();
                const float u = (ac.y() * dx - ac.x() * dy) * inv;
                const float v = (ab.x() * dy - ab.y() * dx) * inv;
                if (u < 0 || v < 0 || u + v > 1)
                    continue;
                const int i = y * w + x;
                const float z = a.z() + u * ab.z() + v * ac.z();
                if (z < depth[i])
                {
                    depth[i] = z;
                    pixels[i] = tint;
                }
            }
        }
    }
    return true;
}
} // namespace

CloudView::CloudView(QQuickItem* parent) : QQuickPaintedItem(parent)
{
    setAcceptedMouseButtons(Qt::LeftButton);
    m_settle.setSingleShot(true);
    connect(&m_settle, &QTimer::timeout, this,
            [this]
            {
                m_interacting = false;
                update();
            });
}

QUrl CloudView::source() const
{
    return m_source;
}
QString CloudView::status() const
{
    return m_status;
}

void CloudView::setSource(const QUrl& url)
{
    if (m_source == url)
        return;
    m_source = url;
    // The view owns the only strong reference. Replacement or destruction cancels parsing.
    m_request = std::make_shared<int>(0);
    const std::weak_ptr<int> request = m_request;
    m_cloud.reset();
    m_status = url.isEmpty() ? QString() : QString("Loading geometry…");
    reset();
    emit sourceChanged();
    emit statusChanged();
    if (url.isEmpty() || request.expired())
        return;
    auto* watcher = new QFutureWatcher<std::shared_ptr<CloudData>>(this);
    connect(watcher, &QFutureWatcherBase::finished, this,
            [this, watcher, request]
            {
                watcher->deleteLater();
                if (request.expired())
                    return;
                m_cloud = watcher->result();
                m_status = m_cloud->status;
                emit statusChanged();
                update();
            });
    watcher->setFuture(QtConcurrent::run(load, url.toLocalFile(), request));
}

void CloudView::reset()
{
    m_settle.stop();
    m_interacting = false;
    m_zoom = 1;
    m_yaw = 0;
    m_pitch = 0;
    update();
}

void CloudView::paint(QPainter* painter)
{
    const QColor background(5, 10, 21);
    painter->fillRect(boundingRect(), background);
    if (!m_cloud || m_cloud->points.isEmpty() || width() < 1 || height() < 1)
        return;
    const int w = std::min(2560, int(width())), h = std::min(1600, int(height()));
    if (m_image.size() != QSize(w, h))
        m_image = QImage(w, h, QImage::Format_RGB32);
    if (m_image.isNull())
        return;
    auto& image = m_image;
    image.fill(background);
    m_depth.fill(std::numeric_limits<float>::max(), w * h);
    auto* depth = m_depth.data();
    const float cy = std::cos(m_yaw), sy = std::sin(m_yaw), cp = std::cos(m_pitch),
                sp = std::sin(m_pitch);
    const float scale = std::min(w, h) * 0.45f * m_zoom;
    const auto& points = std::as_const(m_cloud->points);
    auto project = [&](const QVector3D& v)
    {
        const float z = cy * v.z() - sy * v.x();
        return QVector3D(w * .5f + scale * (cy * v.x() + sy * v.z()),
                         h * .5f + scale * (cp * v.y() - sp * z), scale * (cp * z + sp * v.y()));
    };
    if (!m_cloud->triangles.isEmpty() && (!m_interacting || m_cloud->triangles.size() < 75000))
    {
        m_projected.resize(points.size());
        std::transform(points.cbegin(), points.cend(), m_projected.begin(),
                       [&](const auto& p) { return project(p.position); });
        if (shadeMesh(*m_cloud, m_projected, image, depth))
        {
            painter->drawImage(boundingRect(), image);
            return;
        }
        image.fill(background);
        std::fill_n(depth, w * h, std::numeric_limits<float>::max());
    }
    const int size = points.size() < 25000 ? 3 : 2;
    const qsizetype step = (points.size() + 149999) / 150000;
    for (qsizetype i = 0; i < points.size(); i += step)
    {
        const auto& p = points[i];
        const auto screen = project(p.position);
        const float x = screen.x(), y = screen.y();
        if (x < 0 || x >= w - size || y < 0 || y >= h - size)
            continue;
        const float d = screen.z();
        for (int dy = 0; dy < size; ++dy)
        {
            auto* row = reinterpret_cast<QRgb*>(image.scanLine(int(y) + dy));
            for (int dx = 0; dx < size; ++dx)
            {
                auto& current = depth[(int(y) + dy) * w + int(x) + dx];
                if (d < current)
                {
                    current = d;
                    row[int(x) + dx] = p.color;
                }
            }
        }
    }
    painter->drawImage(boundingRect(), image);
}
void CloudView::mousePressEvent(QMouseEvent* event)
{
    m_last = event->position();
    event->accept();
}
void CloudView::mouseMoveEvent(QMouseEvent* event)
{
    const auto diff = event->position() - m_last;
    m_last = event->position();
    m_yaw -= float(diff.x()) * .01f;
    m_pitch = std::clamp(m_pitch + float(diff.y()) * .01f, -1.5707963f, 1.5707963f);
    orbitChanged();
}
void CloudView::wheelEvent(QWheelEvent* event)
{
    m_zoom = std::clamp(m_zoom * std::exp(event->angleDelta().y() * .001f), .05f, 50.f);
    event->accept();
    orbitChanged();
}
void CloudView::orbitChanged()
{
    m_interacting = true;
    m_settle.start(120);
    update();
}
