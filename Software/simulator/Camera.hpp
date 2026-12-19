#pragma once
#include <QImage>
#include <QPainter>
#include <cmath>
#include <numbers>

namespace arc
{
inline QImage render(double angle)
{
    QImage image(960, 600, QImage::Format_RGB32);
    QPainter p(&image);
    p.setRenderHint(QPainter::Antialiasing);
    QRadialGradient scene(480, 260, 560);
    scene.setColorAt(0, QColor("#455861"));
    scene.setColorAt(1, QColor("#141b22"));
    p.fillRect(image.rect(), scene);
    p.translate(480, 380);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor("#10161b"));
    p.drawEllipse(QRectF(-318, -76, 636, 210));
    p.setBrush(QColor("#283239"));
    p.setPen(QColor("#76828a"));
    p.drawEllipse(QRectF(-318, -105, 636, 210));
    for (int i = 0; i < 72; ++i)
    {
        double a = i * std::numbers::pi / 36;
        double r = i % 6 == 0 ? 280 : 298;
        p.drawLine(QPointF(r * cos(a), r * sin(a) * .33),
                   QPointF(308 * cos(a), 308 * sin(a) * .33));
    }
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(0, 0, 0, 90));
    p.drawEllipse(QRectF(-118, -31, 265, 84));
    // Tapered fluted ceramic vessel, projected onto the simulated turntable.
    constexpr int sides = 16;
    auto vertex = [angle](int i, double radius, double h)
    {
        auto a = angle + i * 2 * std::numbers::pi / sides;
        return QPointF(cos(a) * radius, sin(a) * radius * .33 - h);
    };
    for (int i = 0; i < sides; ++i)
    {
        auto a = angle + (i + .5) * 2 * std::numbers::pi / sides;
        if (sin(a) < 0)
            continue;
        QColor glaze = QColor::fromHsv(i == 2 ? 27 : 165, 138, int(155 + 82 * cos(a - 2.4)));
        auto face = [&](double lo, double hi, double r, double s, QColor color)
        {
            p.setPen(color);
            p.setBrush(color);
            p.drawPolygon(QPolygonF{vertex(i, r, lo), vertex(i + 1, r, lo), vertex(i + 1, s, hi),
                                    vertex(i, s, hi)});
        };
        face(0, 168, 91, 136, glaze);
        face(168, 220, 136, 61, glaze.lighter(118));
        face(220, 274, 61, 61, glaze);
    }
    p.setBrush(QColor("#a1ead7"));
    p.setPen(Qt::NoPen);
    p.drawEllipse(QRectF(-61, -294, 122, 40));
    p.setBrush(QColor("#123331"));
    p.drawEllipse(QRectF(-51, -290, 102, 32));
    return image;
}
} // namespace arc
