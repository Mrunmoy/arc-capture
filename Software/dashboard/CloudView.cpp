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

struct CloudData
{
    struct Point
    {
        QVector3D position;
        QRgb color;
    };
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

bool readPoints(QFile& file, QList<CloudData::Point>& points, qint64& count)
{
    if (file.readLine(128).trimmed() != "ply")
        return false;
    bool ascii = false, format = false, header = false;
    int stride = 0;
    QList<Field> fields;
    const QList<QByteArray> names = {"x", "y", "z", "red", "green", "blue"};
    int seen = 0;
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
            inVertex = false;
        if (!inVertex || line[0] != "property")
            continue;
        if (line.size() != 3 || !bytes(line[1]) || stride >= 1024)
            return false;
        const int index = names.indexOf(line[2]);
        if (index >= 0)
            seen |= 1 << index;
        fields.push_back({line[1], stride, index});
        stride += bytes(line[1]);
    }
    if (!header || (seen & 7) != 7)
        return false;
    const qint64 start = file.pos();
    if (!ascii && file.size() - start < count * stride)
        return false;
    // Sample at a fixed stride to bound CPU and memory during orbit.
    const qint64 step = (count + 149999) / 150000;
    for (qint64 i = 0; i < count; i += step)
    {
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
                if (file.readLine(8192).isEmpty())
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
        auto color = [&](int j) { return static_cast<int>(std::clamp(component[j], 0., 255.)); };
        points.append(CloudData::Point{QVector3D(component[0], component[1], component[2]),
                                       qRgb(color(3), color(4), color(5))});
    }
    return !points.isEmpty();
}

std::shared_ptr<CloudData> load(const QString& path)
{
    auto data = std::make_shared<CloudData>();
    auto& points = data->points;
    QFile file(path);
    qint64 count = 0;
    if (!file.open(QIODevice::ReadOnly) || !readPoints(file, points, count))
    {
        points.clear();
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
    if (points.size() != count)
        data->status += QString(" · %1 shown").arg(points.size());
    return data;
}
} // namespace

CloudView::CloudView(QQuickItem* parent) : QQuickPaintedItem(parent)
{
    setAcceptedMouseButtons(Qt::LeftButton);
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
    const auto request = ++m_request;
    m_cloud.reset();
    m_status = url.isEmpty() ? QString() : QString("Loading geometry…");
    reset();
    emit sourceChanged();
    emit statusChanged();
    if (url.isEmpty())
        return;
    auto* watcher = new QFutureWatcher<std::shared_ptr<CloudData>>(this);
    connect(watcher, &QFutureWatcherBase::finished, this,
            [this, watcher, request]
            {
                watcher->deleteLater();
                if (request != m_request)
                    return;
                m_cloud = watcher->result();
                m_status = m_cloud->status;
                emit statusChanged();
                update();
            });
    watcher->setFuture(QtConcurrent::run(load, url.toLocalFile()));
}

void CloudView::reset()
{
    m_zoom = 1;
    m_yaw = 0;
    m_pitch = 0;
    update();
}

void CloudView::paint(QPainter* painter)
{
    painter->fillRect(boundingRect(), QColor("#14191e"));
    if (!m_cloud || m_cloud->points.isEmpty() || width() < 1 || height() < 1)
        return;
    const int w = std::min(2560, int(width())), h = std::min(1600, int(height()));
    QImage image(w, h, QImage::Format_RGB32);
    image.fill(qRgb(20, 25, 30));
    QList<float> depth(w * h, std::numeric_limits<float>::max());
    const float cy = std::cos(m_yaw), sy = std::sin(m_yaw), cp = std::cos(m_pitch),
                sp = std::sin(m_pitch);
    const float scale = std::min(w, h) * 0.45f * m_zoom;
    const int size = m_cloud->points.size() < 25000 ? 3 : 2;
    for (const auto& p : m_cloud->points)
    {
        const auto& v = p.position;
        const float z = cy * v.z() - sy * v.x();
        const float x = w * 0.5f + scale * (cy * v.x() + sy * v.z());
        const float y = h * 0.5f + scale * (cp * v.y() - sp * z);
        if (x < 0 || x >= w - size || y < 0 || y >= h - size)
            continue;
        const float d = cp * z + sp * v.y();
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
    m_pitch += float(diff.y()) * .01f;
    update();
}
void CloudView::wheelEvent(QWheelEvent* event)
{
    m_zoom = std::clamp(m_zoom * std::exp(event->angleDelta().y() * .001f), .05f, 50.f);
    event->accept();
    update();
}
