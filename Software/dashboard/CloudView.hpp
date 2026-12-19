#ifndef ARC_CLOUD_VIEW_HPP
#define ARC_CLOUD_VIEW_HPP

#include <QQuickPaintedItem>
#include <QUrl>
#include <memory>

struct CloudData;

class CloudView : public QQuickPaintedItem
{
    Q_OBJECT
    Q_PROPERTY(QUrl source READ source WRITE setSource NOTIFY sourceChanged)
    Q_PROPERTY(QString status READ status NOTIFY statusChanged)

  public:
    explicit CloudView(QQuickItem* parent = nullptr);
    QUrl source() const;
    void setSource(const QUrl& url);
    QString status() const;
    Q_INVOKABLE void reset();
    void paint(QPainter* painter) override;

  signals:
    void sourceChanged();
    void statusChanged();

  protected:
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;

  private:
    QUrl m_source;
    QString m_status;
    std::shared_ptr<CloudData> m_cloud;
    quint64 m_request = 0;
    QPointF m_last;
    float m_yaw = 0;
    float m_pitch = 0;
    float m_zoom = 1;
};

#endif
