#include "services/operations/OperationEngine.h"

#include "infra/PathUtils.h"
#include "services/filesystem/ArchiveReader.h"
#include "services/operations/FileOps.h"

#include <QDir>
#include <QMutexLocker>

namespace miaolan {
namespace services {
namespace {

bool waitPausedForExtract(EngineControl &control)
{
    if (control.pause.load()) {
        QMutexLocker locker(&control.mutex);
        while (control.pause.load() && !control.cancel.load()) {
            control.condition.wait(&control.mutex, 100);
        }
    }
    return control.cancel.load();
}

QString uniqueDirectory(const QString &parent, const QString &rawName)
{
    const int dot = rawName.lastIndexOf(QLatin1Char('.'));
    QString base = rawName;
    QString extension;
    if (dot > 0) {
        base = rawName.left(dot);
        extension = rawName.mid(dot);
    }
    for (int index = 0; index < 100000; ++index) {
        const QString candidate =
            index == 0 ? rawName
                       : QStringLiteral("%1 (%2)%3").arg(base).arg(index).arg(extension);
        const QString full = path::child(parent, candidate);
        if (!fileops::pathExists(full)) {
            return full;
        }
    }
    return QString();
}

} // namespace

void OperationEngine::runExtract(const OperationTask &task, EngineControl &control,
                                 TaskOutcome &outcome)
{
    if (task.sources.isEmpty()) {
        outcome.error = QStringLiteral("未指定要解压的压缩包");
        return;
    }
    const QString archiveFile = task.sources.at(0);
    if (!fileops::pathExists(archiveFile)) {
        outcome.error = QStringLiteral("压缩包不存在：%1").arg(archiveFile);
        return;
    }
    if (task.destination.isEmpty()) {
        outcome.error = QStringLiteral("未指定解压目标目录");
        return;
    }
    if (waitPausedForExtract(control)) {
        outcome.cancelled = true;
        outcome.error = QStringLiteral("已取消");
        return;
    }

    QString targetDir = task.destination;
    if (!task.newName.isEmpty()) {
        if (task.newName == QStringLiteral(".") || task.newName == QStringLiteral("..")
            || task.newName.contains(QLatin1Char('/'))) {
            outcome.error = QStringLiteral("目标文件夹名称无效：%1").arg(task.newName);
            return;
        }
        if (!fileops::pathExists(task.destination)) {
            if (!QDir().mkpath(task.destination)) {
                outcome.error = QStringLiteral("无法创建目录：%1").arg(task.destination);
                return;
            }
        }
        targetDir = uniqueDirectory(task.destination, task.newName);
        if (targetDir.isEmpty()) {
            outcome.error = QStringLiteral("无法为目标文件夹生成可用名称");
            return;
        }
    }
    if (!QDir().mkpath(targetDir)) {
        outcome.error = QStringLiteral("无法创建解压目录：%1").arg(targetDir);
        return;
    }

    const quint64 taskId = control.taskId;
    const auto cancelled = [&control]() { return control.cancel.load(); };
    const auto progress = [this, &control, taskId](qint64 done, qint64 total,
                                                    const QString &file) {
        if (waitPausedForExtract(control)) {
            return;
        }
        emit progressChanged(taskId, done, total, file);
    };
    QString error;
    const bool ok = ArchiveReader::extractAll(archiveFile, targetDir, cancelled, progress, &error);
    if (!ok) {
        if (control.cancel.load()) {
            outcome.cancelled = true;
            outcome.error = QStringLiteral("已取消");
        } else {
            outcome.error = error.isEmpty() ? QStringLiteral("解压失败") : error;
        }
        return;
    }
    outcome.success = true;
}

} // namespace services
} // namespace miaolan
