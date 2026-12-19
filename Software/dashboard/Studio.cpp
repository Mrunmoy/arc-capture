#include "Studio.hpp"
#include "../server/reconstruction/backend_selection.hpp"
#include "../simulator/Camera.hpp"
#include <QDateTime>
#include <QDir>
#include <QImageReader>
#include <QSaveFile>
#include <QtConcurrentRun>

using arc::Phase;
namespace
{
struct LocalBackend final : arc::Backend
{
    QString path;
    bool cuda;
    explicit LocalBackend(bool accelerated)
        : path(qEnvironmentVariable(accelerated ? "ARC_GPU" : "ARC_COLMAP")), cuda(accelerated)
    {
    }
    bool supports(arc::Stage stage) const override
    {
        const QFileInfo file(path);
        return file.isFile() && file.isExecutable() && (cuda || stage != arc::Stage::dense);
    }
};
QString engine(bool dense)
{
    LocalBackend gpu(true), cpu(false);
    auto selected =
        arc::selectBackend(dense ? arc::Stage::dense : arc::Stage::alignment, &gpu, &cpu);
    if (!selected)
        return {};
    return selected == &gpu ? gpu.path : cpu.path;
}
QStringList photos(const QString& path)
{
    return QDir(path).entryList({"*.jpg", "*.jpeg", "*.png"}, QDir::Files | QDir::NoSymLinks,
                                QDir::Name);
}
QString copyPhotos(QString source, QString dest, std::atomic_bool& cancelled,
                   const std::function<void(int, QUrl)>& progress)
{
    int copied = 0, skipped = 0;
    const auto names = photos(source);
    progress(int(names.size()), {});
    for (const auto& name : names)
    {
        if (cancelled)
            break;
        auto path = source + "/" + name;
        QImageReader reader(path);
        reader.setScaledSize(reader.size().scaled(256, 256, Qt::KeepAspectRatio));
        if (reader.read().isNull())
        {
            ++skipped;
            continue;
        }
        auto target = dest + "/" + name;
        if (!QFile::copy(path, target + ".partial"))
            return "Copy failed for " + name + ". Check available disk space.";
        if (!QFile::rename(target + ".partial", target))
        {
            QFile::remove(target + ".partial");
            return "Could not save " + name;
        }
        progress(int(names.size()), QUrl::fromLocalFile(target));
        ++copied;
    }
    return QString(cancelled ? "Cancelled · %1 copied · %2 unreadable"
                             : "%1 imported · %2 unreadable · JPG and PNG only")
        .arg(copied)
        .arg(skipped);
}
} // namespace

Studio::Studio(QString dataRoot, Runner runner)
    : runTrial(std::move(runner)), root(QDir(dataRoot).absolutePath())
{
    connect(&frames, &QAbstractItemModel::rowsInserted, this, &Studio::framesChanged);
    connect(&frames, &QAbstractItemModel::modelReset, this, &Studio::framesChanged);
    updateCatalogue();
    tick.setSingleShot(true);
    connect(&tick, &QTimer::timeout, this, &Studio::step);
    connect(&task, &QFutureWatcher<QString>::finished, this,
            [this]
            {
                message = task.result();
                if (mode == "Saving")
                {
                    mode.clear();
                    if (message.isEmpty())
                    {
                        scan.save(scan.pending());
                        frames.append(QUrl::fromLocalFile(savingPath));
                        if (scan.phase() == Phase::Moving)
                            tick.start(450);
                    }
                    else
                        mode = "Reviewing";
                }
                else
                {
                    const bool imported = mode == "Importing";
                    mode = "Reviewing";
                    if (!imported)
                        refresh();
                    if (!saved())
                    {
                        QDir dir(root + "/" + session);
                        if (dir.rmdir("images"))
                            QDir(root).rmdir(session);
                        session.clear();
                        updateCatalogue();
                        emit changed();
                        return;
                    }
                    if (!imported && (cancelled || !message.contains("aligned") ||
                                      message.contains("failed") || message.contains("Cancelled")))
                    {
                        emit changed();
                        return;
                    }
                    QSaveFile result(root + "/" + session + "/summary.txt");
                    if (result.open(QIODevice::WriteOnly))
                    {
                        result.write(message.toUtf8());
                        result.commit();
                    }
                }
                emit changed();
            });
    mode = "Discovering";
}
Studio::~Studio()
{
    cancelled = true;
    task.waitForFinished();
}
QString Studio::state() const
{
    if (!mode.isEmpty() && mode != "Saving")
        return mode;
    static const QStringList names = {"Searching", "Preview",  "Ready",   "Moving",
                                      "Uploading", "Stopping", "Stopped", "Complete"};
    return names.at(static_cast<int>(scan.phase()));
}
bool Studio::busy() const
{
    const auto s = state();
    return s == "Moving" || s == "Uploading" || s == "Stopping" || s == "Aligning" ||
           s == "Importing";
}
bool Studio::alignmentAvailable() const
{
    return !engine(false).isEmpty();
}
bool Studio::denseAvailable() const
{
    return !engine(true).isEmpty();
}
QStringList Studio::sessions() const
{
    return catalogue;
}
void Studio::updateCatalogue()
{
    catalogue =
        QDir(root).entryList({"Scan-*", "Import-*"}, QDir::Dirs | QDir::NoSymLinks, QDir::Time);
    emit sessionsChanged();
}
QUrl Studio::directory() const
{
    return QUrl::fromLocalFile(root + "/" + session);
}
QUrl Studio::preview() const
{
    if (mode == "Discovering" || state() == "Searching" || (state() == "Stopped" && saved() == 0))
        return {};
    if (mode == "Reviewing" || mode == "Aligning" || mode == "Importing")
        return frames.items.isEmpty() ? QUrl() : frames.items.last();
    if (!playback.isEmpty())
        return playback.at(qMin(scan.saved(), replayCount() - 1));
    return QUrl("image://camera/" +
                QString::number(scan.total()
                                    ? double(qMin(scan.saved(), scan.total() - 1)) / scan.total()
                                    : 0.0));
}
void Studio::simulate()
{
    if (busy())
        return;
    resetSource(false);
}
void Studio::browse()
{
    if (!busy())
        resetSource(true);
}
void Studio::resetSource(bool discovering)
{
    tick.stop();
    scan = {};
    playback.clear();
    mode = discovering ? "Discovering" : "";
    if (!discovering)
        tick.start(650);
    message.clear();
    session.clear();
    cloud.clear();
    mesh.clear();
    objectMesh.clear();
    frames.clear();
    emit changed();
}
void Studio::replay()
{
    if (busy() || !saved())
        return;
    auto originals = frames.items;
    simulate();
    playback = std::move(originals);
    emit changed();
}
void Studio::focus(double x, double y)
{
    if (mode.isEmpty() && x >= 0 && y >= 0 && x <= 1 && y <= 1 && scan.focus())
        emit changed();
}
bool Studio::create(const QString& kind)
{
    auto name = kind + "-" + QDateTime::currentDateTime().toString("yyyyMMdd-hhmmsszzz");
    if (!QDir().mkpath(root + "/" + name + "/images"))
    {
        message = "Unable to create a scan folder";
        emit changed();
        return false;
    }
    session = name;
    updateCatalogue();
    frames.clear();
    cloud.clear();
    mesh.clear();
    objectMesh.clear();
    message.clear();
    cancelled = false;
    return true;
}
void Studio::start(int count)
{
    if (!playback.isEmpty())
        count = replayCount();
    if (state() != "Ready" || count < 1 || (playback.isEmpty() && count > 1000) || !create("Scan"))
        return;
    scan.start(count);
    tick.start(450);
    emit changed();
}
void Studio::stop()
{
    if (!mode.isEmpty() && mode != "Saving")
        return;
    scan.stop();
    if (scan.phase() == Phase::Stopped)
    {
        tick.stop();
        if (!saved() && !session.isEmpty())
        {
            QDir dir(root + "/" + session);
            if (dir.rmdir("images"))
                QDir(root).rmdir(session);
            session.clear();
            updateCatalogue();
        }
    }
    emit changed();
}
void Studio::step()
{
    if (scan.phase() == Phase::Searching)
        scan.connectCamera();
    else if (scan.phase() == Phase::Moving)
    {
        scan.settled(scan.pending());
        tick.start(180);
    }
    else if (scan.phase() == Phase::Uploading || scan.phase() == Phase::Stopping)
    {
        const double angle = 2 * std::numbers::pi * scan.saved() / scan.total();
        const auto original =
            playback.isEmpty() ? QString() : playback.at(scan.saved()).toLocalFile();
        const auto suffix = original.isEmpty() ? QString("jpg") : QFileInfo(original).suffix();
        savingPath = root + "/" + session +
                     QString("/images/%1.")
                         .arg(scan.pending(), qMax(4, QString::number(scan.total()).size()), 10,
                              QChar('0')) +
                     suffix;
        mode = "Saving";
        task.setFuture(QtConcurrent::run(
            [path = savingPath, angle, original]() -> QString
            {
                if (!original.isEmpty())
                {
                    if (!QFile::copy(original, path + ".partial"))
                        return "Cannot copy the replay frame.";
                    if (!QFile::rename(path + ".partial", path))
                    {
                        QFile::remove(path + ".partial");
                        return "Cannot save the replay frame.";
                    }
                    return {};
                }
                QSaveFile file(path);
                if (!file.open(QIODevice::WriteOnly) ||
                    !arc::render(angle).save(&file, "JPG", 95) || !file.commit())
                    return "Could not save frame. Check storage.";
                return {};
            }));
    }
    emit changed();
}
void Studio::refresh()
{
    auto dir = root + "/" + session;
    frames.clear();
    cloud.clear();
    mesh.clear();
    objectMesh.clear();
    for (const auto& name : photos(dir + "/images"))
        frames.append(QUrl::fromLocalFile(dir + "/images/" + name));
    for (const auto& name : QDir(dir).entryList({"object-*"}, QDir::Dirs | QDir::NoSymLinks,
                                                QDir::Name | QDir::Reversed))
    {
        auto path = dir + "/" + name + "/mesh.ply";
        if (QFileInfo(path).size() > 128)
        {
            objectMesh = QUrl::fromLocalFile(path);
            break;
        }
    }
    const auto runs = QDir(dir).entryList({"run-*"}, QDir::Dirs, QDir::Name | QDir::Reversed);
    for (const auto file : {"dense.ply", "sparse.ply"})
    {
        for (const auto& run : runs)
        {
            auto path = dir + "/" + run + "/" + file;
            if (QFileInfo(path).size() > 128)
            {
                cloud = QUrl::fromLocalFile(path);
                auto surface = dir + "/" + run + "/mesh.ply";
                if (QFileInfo(surface).size() > 128)
                    mesh = QUrl::fromLocalFile(surface);
                return;
            }
        }
    }
}
void Studio::openSession(const QString& name)
{
    if (busy() || !sessions().contains(name))
        return;
    tick.stop();
    playback.clear();
    mode = "Reviewing";
    session = name;
    refresh();
    QString summary = QFileInfo(cloud.toLocalFile()).absolutePath() + "/summary.txt";
    if (cloud.isEmpty() || !QFileInfo::exists(summary))
        summary = root + "/" + session + "/summary.txt";
    QFile result(summary);
    message = result.open(QIODevice::ReadOnly) ? QString::fromUtf8(result.read(4096)) : QString();
    emit changed();
}
void Studio::importFolder(const QUrl& source)
{
    if (busy() || !source.isLocalFile() || !create("Import"))
        return;
    tick.stop();
    playback.clear();
    mode = "Importing";
    message = "Checking and copying photos";
    importCount = 0;
    auto progress = [this](int total, QUrl url)
    {
        QMetaObject::invokeMethod(
            this,
            [this, total, url]
            {
                if (mode != "Importing")
                    return;
                importCount = total;
                if (!url.isEmpty())
                    frames.append(url);
                emit changed();
            },
            Qt::QueuedConnection);
    };
    task.setFuture(QtConcurrent::run(
        [this, src = source.toLocalFile(), dest = root + "/" + session + "/images", progress]
        { return copyPhotos(src, dest, cancelled, progress); }));
    emit changed();
}
void Studio::align(bool dense)
{
    if (busy() || saved() < 3 || session.isEmpty())
        return;
    auto binary = engine(dense);
    if (!QFileInfo::exists(binary))
    {
        message = "COLMAP unavailable. See setup instructions.";
        emit changed();
        return;
    }
    cancelled = false;
    mode = "Aligning";
    message = "Starting COLMAP";
    auto report = [this](QString progress)
    {
        QMetaObject::invokeMethod(
            this,
            [this, progress]
            {
                if (mode == "Aligning" && !cancelled)
                {
                    static const QMap<QString, QString> labels{
                        {"feature_extractor", "Finding distinctive details in the photos…"},
                        {"exhaustive_matcher", "Matching features across image pairs…"},
                        {"mapper", "Estimating camera positions…"},
                        {"model_analyzer", "Measuring alignment quality…"},
                        {"model_converter", "Saving the sparse point cloud…"},
                        {"image_undistorter", "Removing lens distortion…"},
                        {"patch_match_stereo", "Estimating depth on the GPU…"},
                        {"stereo_fusion", "Combining depth maps into a dense cloud…"},
                        {"poisson_mesher", "Building the surface mesh…"}};
                    message = labels.value(progress, progress);
                    emit changed();
                }
            },
            Qt::QueuedConnection);
    };
    task.setFuture(QtConcurrent::run(
        [run = runTrial, job = arc::Trial{binary,
                                          root + "/" + session,
                                          dense,
                                          cancelled,
                                          report,
                                          denseAvailable() ? engine(true) : QString(),
                                          {}}] { return run(job); }));
    emit changed();
}
void Studio::isolate()
{
    if (busy() || cloud.fileName() != "dense.ply" || !alignmentAvailable())
        return;
    cancelled = false;
    mode = "Aligning";
    message = "Isolating the object above the support plane…";
    auto binary = engine(false);
    task.setFuture(QtConcurrent::run(
        [run = runTrial,
         job =
             arc::Trial{binary, root + "/" + session, true, cancelled, {}, {}, cloud.toLocalFile()}]
        { return run(job); }));
    emit changed();
}
