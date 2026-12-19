#include "trial.hpp"
#include "../processing/tabletop.hpp"

#include <QDataStream>
#include <QDateTime>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QProcess>
#include <QRegularExpression>

namespace
{
quint64 records(const QString& path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return 0;
    QDataStream stream(&file);
    stream.setByteOrder(QDataStream::LittleEndian);
    quint64 count = 0;
    stream >> count;
    return stream.status() == QDataStream::Ok ? count : 0;
}

bool validPly(const QString& path, bool mesh)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly) || file.readLine(32).trimmed() != "ply")
        return false;
    qint64 vertices = 0, faces = 0, stride = 0;
    int faceStride = 13;
    bool vertexBlock = false, binary = false;
    while (file.pos() < 65536 && !file.atEnd())
    {
        const auto line = file.readLine(1024).trimmed();
        if (line == "format binary_little_endian 1.0")
            binary = true;
        if (line.startsWith("element "))
        {
            vertexBlock = line.startsWith("element vertex ");
            if (vertexBlock)
                vertices = line.mid(15).toLongLong();
            if (line.startsWith("element face "))
                faces = line.mid(13).toLongLong();
        }
        if (vertexBlock && line.startsWith("property "))
        {
            const auto type = line.split(' ').value(1);
            if (type == "float" || type == "float32")
                stride += 4;
            else if (type == "uchar" || type == "uint8")
                ++stride;
            else if (type == "double")
                stride += 8;
            else
                return false;
        }
        if (line.startsWith("property list int int "))
            faceStride = 16;
        if (line == "end_header")
        {
            if (!binary || vertices < 1 || stride < 12 || faces < 0 || (mesh && !faces))
                return false;
            const auto remaining = file.size() - file.pos();
            if (vertices > remaining / stride)
                return false;
            return faces <= (remaining - vertices * stride) / faceStride;
        }
    }
    return false;
}

QString logTail(const QString& path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    file.seek(qMax<qint64>(0, file.size() - 8192));
    return QString::fromUtf8(file.readAll());
}
} // namespace

QString arc::Trial::run() const
{
    if (cancelled)
        return "Cancelled";
    const QDir session(folder);
    const QString images = session.absoluteFilePath("images");
    const auto total = QDir(images).entryList({"*.jpg", "*.jpeg", "*.png"}, QDir::Files).size();
    if (total < 3)
        return "Alignment needs at least three overlapping photos.";
    const QString runName = (tabletopInput.isEmpty() ? QString("run-") : QString("object-")) +
                            QDateTime::currentDateTimeUtc().toString("yyyyMMdd-hhmmsszzz");
    if (!session.mkdir(runName))
        return "Cannot create a reconstruction folder.";
    const QString root = session.absoluteFilePath(runName);
    const QString sparse = root + "/sparse", db = root + "/database.db",
                  log = root + "/progress.log";
    if (!QDir().mkpath(sparse))
        return "Cannot create the sparse output folder.";
    QString problem;
    QString executable = binary;
    auto execute = [&](const QString& stage, QStringList args)
    {
        if (cancelled)
        {
            problem = "Cancelled";
            return false;
        }
        if (report)
            report(stage);
        QFile marker(log);
        if (!marker.open(QIODevice::Append) ||
            marker.write(("\n--- " + stage + " ---\n").toUtf8()) < 0)
        {
            problem = "Cannot write progress.log";
            return false;
        }
        marker.close();
        QProcess process;
        process.setWorkingDirectory(root);
        process.setProcessChannelMode(QProcess::MergedChannels);
        process.setStandardOutputFile(log, QIODevice::Append);
        args.prepend(stage);
        process.start(executable, args);
        if (!process.waitForStarted(10000))
        {
            problem = "Cannot launch COLMAP. " + process.errorString();
            return false;
        }
        QElapsedTimer timer;
        timer.start();
        qint64 lastUpdate = 0;
        while (process.state() != QProcess::NotRunning)
        {
            if (cancelled || timer.elapsed() > 4 * 60 * 60 * 1000)
            {
                process.kill();
                process.waitForFinished(5000);
                problem = cancelled ? "Cancelled" : stage + " timed out. See " + log;
                return false;
            }
            process.waitForFinished(150);
            if (stage == "patch_match_stereo" && report && timer.elapsed() - lastUpdate > 1000)
            {
                lastUpdate = timer.elapsed();
                auto tail = logTail(log);
                const auto match = QRegularExpression("Processing view ([0-9]+ / [0-9]+)")
                                       .match(tail.mid(tail.lastIndexOf("Processing view")));
                if (match.hasMatch())
                    report("Depth estimation · view " + match.captured(1));
            }
        }
        if (cancelled)
        {
            problem = "Cancelled";
            return false;
        }
        if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0)
        {
            if (stage == "mapper" && logTail(log).contains("Failed to create any sparse model"))
                problem = "No connected model. Try sharper photos with more overlap. See " + log;
            else
                problem = stage + " failed. See " + log;
            return false;
        }
        return true;
    };

    auto makeMesh = [&]
    {
        const auto tmp = root + "/mesh.part.ply";
        if (!execute("poisson_mesher", {"--input_path", root + "/dense.ply", "--output_path", tmp,
                                        "--PoissonMeshing.depth", "9", "--PoissonMeshing.trim", "7",
                                        "--PoissonMeshing.num_threads", "6"}))
            return false;
        if (cancelled || !validPly(tmp, true) || !QFile::rename(tmp, root + "/mesh.ply"))
        {
            problem = cancelled ? "Cancelled" : "Could not publish surface mesh. See " + log;
            return false;
        }
        return true;
    };
    if (!tabletopInput.isEmpty())
    {
        if (report)
            report("Removing the support plane…");
        auto error = isolateTabletop(tabletopInput, root + "/dense.ply", cancelled);
        if (!error.isEmpty())
            return error;
        if (!makeMesh())
            return problem;
        return "Object mesh ready. Inspect the base for missing detail.";
    }
    auto match = [&]()
    {
        auto attempt = [&](bool gpu)
        {
            return execute("exhaustive_matcher",
                           {"--database_path", db, "--FeatureMatching.use_gpu", gpu ? "1" : "0",
                            "--FeatureMatching.num_threads", "6"});
        };
        if (!gpuMatcher.isEmpty())
        {
            executable = gpuMatcher;
            const bool ok = attempt(true);
            executable = binary;
            if (ok || cancelled)
                return ok;
            if (report)
                report("GPU matching unavailable. Retrying on CPU.");
        }
        return attempt(false);
    };
    // Let COLMAP group images by camera metadata. Folder imports can contain mixed lenses.
    if (!execute("feature_extractor",
                 {"--database_path", db, "--image_path", images, "--FeatureExtraction.use_gpu", "0",
                  "--FeatureExtraction.max_image_size", "1600", "--FeatureExtraction.num_threads",
                  "6", "--SiftExtraction.max_num_features", "4096"}) ||
        !match() ||
        !execute("mapper", {"--database_path", db, "--image_path", images, "--output_path", sparse,
                            "--Mapper.min_model_size", "3", "--Mapper.num_threads", "6"}))
        return problem;

    quint64 best = 0;
    QString model;
    for (const auto& name : QDir(sparse).entryList(QDir::Dirs | QDir::NoDotAndDotDot))
    {
        const auto candidate = sparse + "/" + name;
        const auto count = records(candidate + "/images.bin");
        if (count > best && records(candidate + "/points3D.bin") > 0)
        {
            best = count;
            model = candidate;
        }
    }
    if (best < 3)
        return "No connected reconstruction. Try more overlapping, sharp views.";
    if (!execute("model_analyzer", {"--path", model}))
        return problem;
    const auto error =
        QRegularExpression("Mean reprojection error: +([0-9.]+)px").match(logTail(log)).captured(1);
    QString summary = QString("%1 of %2 aligned · %3 sparse points")
                          .arg(best)
                          .arg(total)
                          .arg(records(model + "/points3D.bin"));
    if (!error.isEmpty())
        summary += QString(" · %1 px mean reprojection error").arg(error.toDouble(), 0, 'f', 2);

    // Publish only finished files so a cancelled job cannot expose a truncated PLY.
    auto publish = [&](const QString& name, bool mesh = false)
    {
        if (cancelled)
        {
            problem = "Cancelled";
            return false;
        }
        const auto tmp = root + "/" + name + ".part.ply";
        if (validPly(tmp, mesh) && QFile::rename(tmp, root + "/" + name + ".ply"))
            return true;
        problem = "No usable " + name + " output. See " + log;
        return false;
    };
    if (!execute("model_converter", {"--input_path", model, "--output_path",
                                     root + "/sparse.part.ply", "--output_type", "PLY"}) ||
        !publish("sparse"))
        return problem;
    auto record = [&](const QString& text)
    {
        QFile summaryFile(root + "/summary.txt");
        if (summaryFile.open(QIODevice::WriteOnly))
            summaryFile.write(text.toUtf8());
        return text;
    };
    if (!dense)
        return record(summary);
    const auto work = root + "/dense";
    if (!execute("image_undistorter",
                 {"--image_path", images, "--input_path", model, "--output_path", work,
                  "--max_image_size", "1024", "--num_threads", "6"}) ||
        !execute("patch_match_stereo",
                 {"--workspace_path", work, "--PatchMatchStereo.geom_consistency", "1",
                  "--PatchMatchStereo.num_iterations", "3"}) ||
        !execute("stereo_fusion",
                 {"--workspace_path", work, "--output_path", root + "/dense.part.ply",
                  "--input_type", "geometric", "--StereoFusion.num_threads", "6"}) ||
        !publish("dense") || !makeMesh())
        return summary + " · " + problem;
    return record(summary + " · Mesh ready");
}
