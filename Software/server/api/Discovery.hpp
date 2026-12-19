#pragma once
#include <QElapsedTimer>
#include <QMap>
#include <QNetworkInterface>
#include <QTimer>
#include <QUdpSocket>
#include <QVariantList>

namespace arc
{
class Discovery final : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantList devices READ devices NOTIFY changed)
    Q_PROPERTY(QString issue MEMBER issue NOTIFY changed)
    Q_PROPERTY(bool demos MEMBER demos NOTIFY changed)
  public:
    QVariantList devices() const
    {
        return visible;
    }
    void start();
    void receive(const QByteArray& packet, qint64 now);
    void expire(qint64 now);
    Q_INVOKABLE void setDemos(bool enabled);
  signals:
    void changed();

  private:
    struct Service
    {
        QString name, host;
        quint16 port = 0;
        QVariantMap metadata;
        qint64 ptr = 0, srv = 0, txt = 0;
    };
    QMap<QByteArray, Service> services;
    QVariantList visible;
    QString issue;
    bool demos = false;
    QUdpSocket socket;
    QTimer clock;
    QElapsedTimer elapsed;
    qint64 nextBrowse = 0;
    QList<QNetworkInterface> interfaces;
    void browse();
    void drain();
};
} // namespace arc
