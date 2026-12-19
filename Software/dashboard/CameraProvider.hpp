#pragma once
#include "../simulator/Camera.hpp"
#include <QQuickImageProvider>
class CameraProvider : public QQuickImageProvider
{
  public:
    CameraProvider() : QQuickImageProvider(Image) {}
    QImage requestImage(const QString& id, QSize* size, const QSize&) override
    {
        auto frame = arc::render(id.toDouble() * 2 * std::numbers::pi);
        if (size)
            *size = frame.size();
        return frame;
    }
};
