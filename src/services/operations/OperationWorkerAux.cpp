#include "services/operations/OperationEngine.h"

#include "infra/PathUtils.h"
#include "platform/linux/Trash.h"
#include "services/operations/FileOps.h"

#include <QByteArray>
#include <QDir>
#include <QFile>
#include <QMutexLocker>
#include <QStringList>

#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

namespace miaolan {
namespace services {
namespace {

bool validName(const QString &name)
{
    return !name.isEmpty() && name != QStringLiteral(".") && name != QStringLiteral("..")
           && !name.contains(QLatin1Char('/')) && !name.contains(QChar(QLatin1Char('\0')));
}

QString parentDirOf(const QString &rawPath)
{
    const QString cleaned = path::clean(rawPath);
    const int slash = cleaned.lastIndexOf(QLatin1Char('/'));
    if (slash <= 0) {
        return QStringLiteral("/");
    }
    return cleaned.left(slash);
}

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

void OperationEngine::runRename(const OperationTask &task, EngineControl &control,
                                TaskOutcome &outcome)
{
    if (task.sources.isEmpty()) {
        outcome.error = QStringLiteral("未指定要重命名的项目");
        return;
    }
    if (!validName(task.newName)) {
        outcome.error = QStringLiteral("名称无效：不能为空、不能包含 /");
        return;
    }
    const QString source = task.sources.at(0);
    if (!fileops::pathExists(source)) {
        outcome.error = QStringLiteral("项目不存在：%1").arg(source);
        return;
    }
    const QString parent = parentDirOf(source);
    QString target = path::child(parent, task.newName);
    if (target == source) {
        outcome.success = true;
        return;
    }
    if (fileops::pathExists(target)) {
        const domain::ConflictChoice choice = askConflict(control, task.id, source, target);
        if (control.cancel.load()) {
            outcome.cancelled = true;
            outcome.error = QStringLiteral("已取消");
            return;
        }
        if (choice == domain::ConflictChoice::Skip) {
            outcome.success = true;
            return;
        }
        if (choice == domain::ConflictChoice::RenameNew) {
            target = uniqueTarget(parent, task.newName);
            if (target.isEmpty()) {
                outcome.error = QStringLiteral("无法为目标生成可用名称");
                return;
            }
        } else if (choice == domain::ConflictChoice::Overwrite) {
            if (isSameOrUnder(target, source)) {
                outcome.error = QStringLiteral("不能把文件夹移动到自身内部");
                return;
            }
            QString removeError;
            if (!fileops::removeEntry(target, &removeError)) {
                outcome.error = removeError;
                return;
            }
        }
    }
    QString ioError;
    if (!fileops::moveEntry(source, target, makeIOControl(control), &ioError)) {
        if (control.cancel.load()) {
            outcome.cancelled = true;
            outcome.error = QStringLiteral("已取消");
        } else {
            outcome.error = ioError;
        }
        return;
    }
    outcome.undo.from = QStringList{source};
    outcome.undo.to = QStringList{target};
    outcome.hasUndo = true;
    outcome.success = true;
}

void OperationEngine::runTrash(const OperationTask &task, EngineControl &control,
                               TaskOutcome &outcome)
{
    for (const QString &source : task.sources) {
        if (waitForPause(control)) {
            outcome.cancelled = true;
            outcome.error = QStringLiteral("已取消");
            return;
        }
        const platform::TrashResult result = platform::Trash::moveToTrash(source);
        if (!result.ok) {
            outcome.error = result.error;
            return;
        }
        outcome.undo.from.append(source);
        outcome.undo.to.append(result.trashedPath);
        outcome.undo.trashInfo.append(result.infoPath);
        outcome.hasUndo = true;
    }
    outcome.success = true;
}

void OperationEngine::runDeleteForever(const OperationTask &task, EngineControl &control,
                                       TaskOutcome &outcome)
{
    for (const QString &source : task.sources) {
        if (waitForPause(control)) {
            outcome.cancelled = true;
            outcome.error = QStringLiteral("已取消");
            return;
        }
        QString removeError;
        if (!fileops::removeEntry(source, &removeError)) {
            outcome.error = removeError;
            return;
        }
    }
    outcome.success = true;
}

void OperationEngine::runCreate(const OperationTask &task, EngineControl &control,
                                TaskOutcome &outcome)
{
    if (!validName(task.newName)) {
        outcome.error = QStringLiteral("名称无效：不能为空、不能包含 /");
        return;
    }
    const QString parent = task.destination;
    QString target = path::child(parent, task.newName);
    if (fileops::pathExists(target)) {
        const domain::ConflictChoice choice = askConflict(control, task.id, target, target);
        if (control.cancel.load()) {
            outcome.cancelled = true;
            outcome.error = QStringLiteral("已取消");
            return;
        }
        if (choice == domain::ConflictChoice::Skip) {
            outcome.success = true;
            return;
        }
        if (choice == domain::ConflictChoice::RenameNew) {
            target = uniqueTarget(parent, task.newName);
            if (target.isEmpty()) {
                outcome.error = QStringLiteral("无法为目标生成可用名称");
                return;
            }
        } else if (choice == domain::ConflictChoice::Overwrite) {
            QString removeError;
            if (!fileops::removeEntry(target, &removeError)) {
                outcome.error = removeError;
                return;
            }
        }
    }
    const QByteArray encoded = QFile::encodeName(target);
    if (task.kind == domain::OpKind::NewFolder) {
        if (::mkdir(encoded.constData(), 0755) != 0) {
            outcome.error = QStringLiteral("无法新建文件夹 %1：%2")
                                .arg(target, QString::fromLocal8Bit(std::strerror(errno)));
            return;
        }
    } else {
        const int fd = ::open(encoded.constData(), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0644);
        if (fd < 0) {
            outcome.error = QStringLiteral("无法新建文件 %1：%2")
                                .arg(target, QString::fromLocal8Bit(std::strerror(errno)));
            return;
        }
        qint64 written = 0;
        bool writeOk = true;
        while (written < task.newContent.size()) {
            const ssize_t count =
                ::write(fd, task.newContent.constData() + written,
                        static_cast<size_t>(task.newContent.size() - written));
            if (count <= 0) {
                writeOk = false;
                break;
            }
            written += count;
        }
        ::close(fd);
        if (!writeOk) {
            ::unlink(encoded.constData());
            outcome.error = QStringLiteral("写入文件 %1 失败：%2")
                                .arg(target, QString::fromLocal8Bit(std::strerror(errno)));
            return;
        }
    }
    outcome.undo.to = QStringList{target};
    outcome.hasUndo = true;
    outcome.success = true;
}

void OperationEngine::runUndo(const OperationTask &task, EngineControl &control,
                              TaskOutcome &outcome)
{
    const UndoRecord &record = task.undoRecord;
    QString ioError;
    switch (record.kind) {
    case domain::OpKind::Copy:
    case domain::OpKind::NewFolder:
    case domain::OpKind::NewFile:
        for (const QString &created : record.to) {
            if (!fileops::pathExists(created)) {
                continue;
            }
            if (waitForPause(control)) {
                outcome.cancelled = true;
                outcome.error = QStringLiteral("已取消");
                return;
            }
            const platform::TrashResult result = platform::Trash::moveToTrash(created);
            if (!result.ok) {
                outcome.error = result.error;
                return;
            }
        }
        break;
    case domain::OpKind::Move:
    case domain::OpKind::Rename:
        for (int index = 0; index < record.to.size() && index < record.from.size(); ++index) {
            const QString movedTo = record.to.at(index);
            const QString original = record.from.at(index);
            if (!fileops::pathExists(movedTo)) {
                outcome.error = QStringLiteral("撤销失败：%1 已不存在").arg(movedTo);
                return;
            }
            if (fileops::pathExists(original)) {
                outcome.error = QStringLiteral("撤销失败：原位置已存在 %1").arg(original);
                return;
            }
            const QString parent = parentDirOf(original);
            if (!parent.isEmpty() && !QDir().mkpath(parent)) {
                outcome.error = QStringLiteral("撤销失败：无法创建目录 %1").arg(parent);
                return;
            }
            if (!fileops::moveEntry(movedTo, original, makeIOControl(control), &ioError)) {
                outcome.error = ioError;
                return;
            }
        }
        break;
    case domain::OpKind::Trash:
        for (const QString &infoPath : record.trashInfo) {
            QString restoredPath;
            QString restoreError;
            if (!platform::Trash::restore(infoPath, &restoredPath, &restoreError)) {
                outcome.error = restoreError;
                return;
            }
        }
        break;
    case domain::OpKind::BatchRename:
        undoBatchRename(record, control, outcome);
        if (!outcome.error.isEmpty() || outcome.cancelled) {
            return;
        }
        break;
    default:
        break;
    }
    outcome.success = true;
}


} // namespace services
} // namespace miaolan
