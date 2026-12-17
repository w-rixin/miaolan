#include "services/operations/OperationEngine.h"

#include "infra/PathUtils.h"
#include "platform/linux/Trash.h"
#include "services/operations/FileOps.h"

#include <QDir>
#include <QFile>
#include <QMutexLocker>

#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

namespace miaolan {
namespace services {
namespace {


bool isSameOrUnder(const QString &candidate, const QString &dir)
{
    const QString cleanedCandidate = path::clean(candidate);
    const QString cleanedDir = path::clean(dir);
    if (cleanedCandidate == cleanedDir) {
        return true;
    }
    if (cleanedDir == QStringLiteral("/")) {
        return cleanedCandidate.startsWith(QLatin1Char('/'));
    }
    return cleanedCandidate.startsWith(cleanedDir + QLatin1Char('/'));
}

QString uniqueTarget(const QString &dir, const QString &name)
{
    QString base = name;
    QString extension;
    const int dot = name.lastIndexOf(QLatin1Char('.'));
    if (dot > 0) {
        base = name.left(dot);
        extension = name.mid(dot);
    }
    for (int index = 1; index < 100000; ++index) {
        const QString candidate =
            QStringLiteral("%1 (%2)%3").arg(base).arg(index).arg(extension);
        const QString full = path::child(dir, candidate);
        if (!fileops::pathExists(full)) {
            return full;
        }
    }
    return QString();
}

bool waitForPause(EngineControl &control)
{
    if (control.pause.load()) {
        QMutexLocker locker(&control.mutex);
        while (control.pause.load() && !control.cancel.load()) {
            control.condition.wait(&control.mutex, 100);
        }
    }
    return control.cancel.load();
}

fileops::IOControl makeIOControl(EngineControl &control)
{
    fileops::IOControl io;
    io.cancelled = [&control]() { return control.cancel.load(); };
    io.waitIfPaused = [&control]() { waitForPause(control); };
    return io;
}

} // namespace

domain::ConflictChoice OperationEngine::askConflict(EngineControl &control, quint64 taskId,
                                                     const QString &sourcePath,
                                                     const QString &targetPath)
{
    {
        QMutexLocker locker(&control.mutex);
        if (control.applyToAll) {
            return control.allChoice;
        }
        control.conflictPending = true;
        control.conflictChoice = domain::ConflictChoice::Skip;
    }
    emit conflictDetected(taskId, sourcePath, targetPath);
    QMutexLocker locker(&control.mutex);
    while (control.conflictPending && !control.cancel.load()) {
        control.condition.wait(&control.mutex);
    }
    if (control.cancel.load()) {
        return domain::ConflictChoice::Skip;
    }
    return control.conflictChoice;
}

TaskOutcome OperationEngine::executeTask(const OperationTask &task, EngineControl &control)
{
    TaskOutcome outcome;
    outcome.undo.kind = task.kind;
    outcome.undo.description = describeTask(task);
    switch (task.kind) {
    case domain::OpKind::Copy:
    case domain::OpKind::Move:
        runTransfer(task, control, outcome);
        break;
    case domain::OpKind::Rename:
        runRename(task, control, outcome);
        break;
    case domain::OpKind::Trash:
        runTrash(task, control, outcome);
        break;
    case domain::OpKind::DeleteForever:
        runDeleteForever(task, control, outcome);
        break;
    case domain::OpKind::NewFolder:
    case domain::OpKind::NewFile:
        runCreate(task, control, outcome);
        break;
    case domain::OpKind::BatchRename:
        runBatchRename(task, control, outcome);
        break;
    case domain::OpKind::ExtractArchive:
        runExtract(task, control, outcome);
        break;
    case domain::OpKind::ArchiveEdit:
        runArchiveEdit(task, control, outcome);
        break;
    case domain::OpKind::Undo:
        runUndo(task, control, outcome);
        break;
    }
    if (control.cancel.load() && !outcome.success) {
        outcome.cancelled = true;
        outcome.error = QStringLiteral("已取消");
        outcome.hasUndo = false;
    }
    return outcome;
}

void OperationEngine::runTransfer(const OperationTask &task, EngineControl &control,
                                  TaskOutcome &outcome)
{
    const bool isMove = task.kind == domain::OpKind::Move;
    const QString destDir = task.destination;
    qint64 totalBytes = 0;
    for (const QString &source : task.sources) {
        totalBytes += fileops::totalSize(source);
    }
    qint64 doneBytes = 0;
    QString currentFile;
    emit progressChanged(task.id, 0, totalBytes, QString());

    for (const QString &source : task.sources) {
        if (waitForPause(control)) {
            outcome.cancelled = true;
            outcome.error = QStringLiteral("已取消");
            return;
        }
        currentFile = source;
        struct stat sourceStat {};
        if (::lstat(QFile::encodeName(source).constData(), &sourceStat) != 0) {
            outcome.error = QStringLiteral("无法读取 %1：%2")
                                .arg(source, QString::fromLocal8Bit(std::strerror(errno)));
            return;
        }
        const bool sourceIsDir = S_ISDIR(sourceStat.st_mode);
        if (sourceIsDir && isSameOrUnder(destDir, source)) {
            outcome.error = QStringLiteral("不能把文件夹复制到自身内部：%1").arg(source);
            return;
        }
        const QString name = path::displayName(source);
        QString target = path::child(destDir, name);
        bool mergeDirectory = false;
        if (path::clean(target) == path::clean(source)) {
            if (isMove) {
                continue; // 移动到原位置：无需操作
            }
            target = uniqueTarget(destDir, name);
            if (target.isEmpty()) {
                outcome.error = QStringLiteral("无法为目标生成可用名称");
                return;
            }
        } else if (fileops::pathExists(target)) {
            const domain::ConflictChoice choice =
                task.conflictPolicy == domain::ConflictChoice::Ask
                    ? askConflict(control, task.id, source, target)
                    : task.conflictPolicy;
            if (control.cancel.load()) {
                outcome.cancelled = true;
                outcome.error = QStringLiteral("已取消");
                return;
            }
            if (choice == domain::ConflictChoice::Skip) {
                continue;
            }
            if (choice == domain::ConflictChoice::RenameNew) {
                target = uniqueTarget(destDir, name);
                if (target.isEmpty()) {
                    outcome.error = QStringLiteral("无法为目标生成可用名称");
                    return;
                }
            } else if (choice == domain::ConflictChoice::Overwrite) {
                struct stat targetStat {};
                const bool targetIsDir =
                    ::lstat(QFile::encodeName(target).constData(), &targetStat) == 0
                    && S_ISDIR(targetStat.st_mode);
                if (sourceIsDir && targetIsDir) {
                    mergeDirectory = true;
                } else {
                    QString removeError;
                    if (!fileops::removeEntry(target, &removeError)) {
                        outcome.error = removeError;
                        return;
                    }
                }
            }
        }

        fileops::IOControl io = makeIOControl(control);
        io.onBytes = [this, taskId = task.id, &doneBytes, totalBytes, &currentFile](qint64 bytes) {
            doneBytes += bytes;
            emit progressChanged(taskId, doneBytes, totalBytes, currentFile);
        };
        QString ioError;
        bool ok = false;
        if (!isMove) {
            ok = fileops::copyEntry(source, target, io, &ioError);
        } else if (mergeDirectory) {
            ok = fileops::copyEntry(source, target, io, &ioError);
            if (ok) {
                ok = fileops::removeEntry(source, &ioError);
            }
        } else {
            ok = fileops::moveEntry(source, target, io, &ioError);
        }
        if (!ok) {
            if (control.cancel.load()) {
                outcome.cancelled = true;
                outcome.error = QStringLiteral("已取消");
            } else {
                outcome.error = ioError;
            }
            return;
        }
        outcome.undo.from.append(source);
        outcome.undo.to.append(target);
        outcome.hasUndo = true;
        emit progressChanged(task.id, doneBytes, totalBytes, source);
    }
    outcome.success = true;
}

} // namespace services
} // namespace miaolan
