#pragma once
#include "../server/api/Discovery.hpp"
#include "../server/capture/scan.hpp"
#include "../server/reconstruction/trial.hpp"
#include <QAbstractListModel>
#include <QFutureWatcher>
#include <QTimer>
#include <QUrl>
#include <atomic>

class Gallery final : public QAbstractListModel
{
  public:
    int rowCount(const QModelIndex& parent = {}) const override
    {
        return parent.isValid() ? 0 : int(items.size());
    }
    QHash<int, QByteArray> roleNames() const override
    {
        return {{Qt::UserRole, "photoUrl"}};
    }
    QVariant data(const QModelIndex& index, int role) const override
    {
        if (role != Qt::UserRole || index.row() < 0 || index.row() >= items.size())
            return {};
        return items.at(index.row());
    }
    void append(const QUrl& url)
    {
        beginInsertRows({}, rowCount(), rowCount());
        items.append(url);
        endInsertRows();
    }
    void clear()
    {
        beginResetModel();
        items.clear();
        endResetModel();
    }
    QList<QUrl> items;
};
class Studio : public QObject
{
    Q_OBJECT
    Q_PROPERTY(arc::Discovery* discovery READ discovery CONSTANT)
    Q_PROPERTY(QString state READ state NOTIFY changed)
    Q_PROPERTY(QString message MEMBER message NOTIFY changed)
    Q_PROPERTY(int replayCount READ replayCount NOTIFY changed)
    Q_PROPERTY(int total READ total NOTIFY changed)
    Q_PROPERTY(int saved READ saved NOTIFY changed)
    Q_PROPERTY(QUrl preview READ preview NOTIFY changed)
    Q_PROPERTY(QList<QUrl> frames READ urls NOTIFY framesChanged)
    Q_PROPERTY(QAbstractItemModel* gallery READ gallery CONSTANT)
    Q_PROPERTY(bool cancelling READ cancelling NOTIFY changed)
    Q_PROPERTY(bool alignmentAvailable READ alignmentAvailable CONSTANT)
    Q_PROPERTY(QStringList sessions READ sessions NOTIFY sessionsChanged)
    Q_PROPERTY(QString session MEMBER session NOTIFY changed)
    Q_PROPERTY(QUrl objectMesh MEMBER objectMesh NOTIFY changed)
    Q_PROPERTY(QUrl mesh MEMBER mesh NOTIFY changed)
    Q_PROPERTY(QUrl cloud MEMBER cloud NOTIFY changed)
    Q_PROPERTY(bool denseAvailable READ denseAvailable CONSTANT)
    Q_PROPERTY(QUrl directory READ directory NOTIFY changed)
  public:
    using Runner = std::function<QString(const arc::Trial&)>;
    explicit Studio(
        QString dataRoot, Runner runner = [](const arc::Trial& trial) { return trial.run(); });
    ~Studio() override;
    QString state() const;
    int total() const
    {
        return mode == "Importing"                    ? importCount
               : (mode.isEmpty() || mode == "Saving") ? scan.total()
                                                      : saved();
    }
    int saved() const
    {
        return frames.rowCount();
    }
    QList<QUrl> urls() const
    {
        return frames.items;
    }
    QAbstractItemModel* gallery()
    {
        return &frames;
    }
    bool cancelling() const
    {
        return cancelled && busy();
    }
    bool alignmentAvailable() const;
    QUrl preview() const;
    QStringList sessions() const;
    QUrl directory() const;
    bool denseAvailable() const;
    arc::Discovery* discovery()
    {
        return &directoryModel;
    }
    Q_INVOKABLE void browse();
    Q_INVOKABLE void simulate();
    Q_INVOKABLE void replay();
    int replayCount() const
    {
        return int(playback.size());
    }
    Q_INVOKABLE void focus(double x, double y);
    Q_INVOKABLE void start(int count);
    Q_INVOKABLE void stop();
    Q_INVOKABLE void openSession(const QString& name);
    Q_INVOKABLE void importFolder(const QUrl& source);
    Q_INVOKABLE void align(bool dense);
    Q_INVOKABLE void isolate();
    Q_INVOKABLE void cancelJob()
    {
        if (mode == "Importing" || mode == "Aligning")
        {
            cancelled = true;
            message = "Cancelling…";
            emit changed();
        }
    }
  signals:
    void changed();
    void framesChanged();
    void sessionsChanged();

  private:
    arc::Discovery directoryModel;
    Runner runTrial;
    QString root, session, mode, message;
    Gallery frames;
    QList<QUrl> playback;
    QString savingPath;
    int importCount = 0;
    QStringList catalogue;
    void updateCatalogue();
    QUrl cloud, mesh, objectMesh;
    arc::Scan scan;
    QTimer tick;
    QFutureWatcher<QString> task;
    std::atomic_bool cancelled = false;
    bool busy() const;
    void resetSource(bool discovering);
    void step();
    bool create(const QString& kind);
    void refresh();
};
