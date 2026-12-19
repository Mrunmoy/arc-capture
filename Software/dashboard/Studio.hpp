#pragma once
#include "../server/capture/scan.hpp"
#include <QFutureWatcher>
#include <QTimer>
#include <QUrl>
#include <atomic>

class Studio : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString state READ state NOTIFY changed)
    Q_PROPERTY(QString message MEMBER message NOTIFY changed)
    Q_PROPERTY(int total READ total NOTIFY changed)
    Q_PROPERTY(int saved READ saved NOTIFY changed)
    Q_PROPERTY(QUrl preview READ preview NOTIFY changed)
    Q_PROPERTY(QList<QUrl> frames MEMBER frames NOTIFY changed)
    Q_PROPERTY(QStringList sessions READ sessions NOTIFY changed)
    Q_PROPERTY(QString session MEMBER session NOTIFY changed)
    Q_PROPERTY(QUrl cloud MEMBER cloud NOTIFY changed)
    Q_PROPERTY(bool denseAvailable READ denseAvailable CONSTANT)
    Q_PROPERTY(QUrl directory READ directory NOTIFY changed)
  public:
    explicit Studio(QString dataRoot);
    ~Studio() override;
    QString state() const;
    int total() const
    {
        return mode.isEmpty() ? scan.total() : saved();
    }
    int saved() const
    {
        return int(frames.size());
    }
    QUrl preview() const;
    QStringList sessions() const;
    QUrl directory() const;
    bool denseAvailable() const;
    Q_INVOKABLE void simulate();
    Q_INVOKABLE void focus(double x, double y);
    Q_INVOKABLE void start(int count);
    Q_INVOKABLE void stop();
    Q_INVOKABLE void openSession(const QString& name);
    Q_INVOKABLE void importFolder(const QUrl& source);
    Q_INVOKABLE void align(bool dense);
    Q_INVOKABLE void cancelJob()
    {
        cancelled = true;
    }
  signals:
    void changed();

  private:
    QString root, session, mode, message;
    QList<QUrl> frames;
    QUrl cloud;
    arc::Scan scan;
    QTimer tick;
    QFutureWatcher<QString> task;
    std::atomic_bool cancelled = false;
    bool busy() const;
    void step();
    bool create(const QString& kind);
    void refresh();
};
