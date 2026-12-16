#include "commands/RemoteController.h"

#include "infra/Runnable.h"
#include "services/remote/RemoteClient.h"

#include <QMetaObject>
#include <QPointer>

namespace miaolan {
namespace commands {
namespace {

constexpr int kMaxFileNameLength = 255;

QString baseName(const QString &path)
{
    const int slash = path.lastIndexOf(QLatin1Char('/'));
    return slash >= 0 ? path.mid(slash + 1) : path;
}

} // namespace

quint64 RemoteController::rejectTransfer(const QString &connectionId, const QString &message)
{
    const quint64 requestId = ++m_nextRequest;
    const QString connId = connectionId;
    QMetaObject::invokeMethod(
        this,
        [this, requestId, connId, message]() {
            emit transferFinished(requestId, connId, QString(), false, message);
        },
        Qt::QueuedConnection);
    return requestId;
}

quint64 RemoteController::makeRemoteDirectory(const QString &connectionId,
                                              const QString &parentDir, const QString &name)
{
    const domain::RemoteConnection *connection = findConnection(connectionId);
    if (!connection) {
        return rejectTransfer(connectionId,
                              tr("未找到远程连接：%1").arg(connectionId.trimmed()));
    }
    const QString trimmedName = name.trimmed();
    if (!domain::isSafeRemoteName(trimmedName) || trimmedName.size() > kMaxFileNameLength) {
        return rejectTransfer(connectionId, tr("文件夹名称无效：%1").arg(name));
    }
    QString dir;
    QString error;
    if (!domain::normalizeRemotePath(parentDir, &dir, &error)) {
        return rejectTransfer(connectionId, error);
    }
    const QString target = domain::joinRemotePath(dir, trimmedName);
    if (target.isEmpty()) {
        return rejectTransfer(connectionId, tr("远程目录无效：%1").arg(parentDir));
    }

    const quint64 requestId = ++m_nextRequest;
    const domain::RemoteConnection conn = *connection;
    const QString password = passwordFor(conn.id);
    beginRequest();
    QPointer<RemoteController> guard(this);
    infra::runInPool([guard, requestId, conn, target, password]() {
        QString opError;
        const bool ok = services::RemoteClient::makeDirectory(conn, target, password, &opError);
        if (!guard) {
            return;
        }
        QMetaObject::invokeMethod(
            guard.data(),
            [guard, requestId, conn, target, ok, opError]() {
                if (!guard) {
                    return;
                }
                guard->endRequest();
                const QString message =
                    ok ? guard->tr("已新建文件夹：%1").arg(target)
                       : guard->tr("新建文件夹失败：%1").arg(opError);
                emit guard->transferFinished(requestId, conn.id, message, ok,
                                             ok ? QString() : opError);
            },
            Qt::QueuedConnection);
    });
    return requestId;
}

quint64 RemoteController::renameRemoteEntry(const QString &connectionId, const QString &remotePath,
                                            const QString &newName)
{
    const domain::RemoteConnection *connection = findConnection(connectionId);
    if (!connection) {
        return rejectTransfer(connectionId,
                              tr("未找到远程连接：%1").arg(connectionId.trimmed()));
    }
    QString from;
    QString error;
    if (!domain::normalizeRemotePath(remotePath, &from, &error)) {
        return rejectTransfer(connectionId, error);
    }
    if (from == QLatin1String("/")) {
        return rejectTransfer(connectionId, tr("不能重命名远程根目录"));
    }
    const QString trimmedName = newName.trimmed();
    if (!domain::isSafeRemoteName(trimmedName) || trimmedName.size() > kMaxFileNameLength) {
        return rejectTransfer(connectionId, tr("名称无效：%1").arg(newName));
    }
    const QString to = domain::joinRemotePath(domain::parentRemotePath(from), trimmedName);
    if (to.isEmpty()) {
        return rejectTransfer(connectionId, tr("目标路径无效：%1").arg(newName));
    }
    if (to == from) {
        return rejectTransfer(connectionId, tr("新名称与原名称相同"));
    }

    const quint64 requestId = ++m_nextRequest;
    const domain::RemoteConnection conn = *connection;
    const QString password = passwordFor(conn.id);
    beginRequest();
    QPointer<RemoteController> guard(this);
    infra::runInPool([guard, requestId, conn, from, to, password]() {
        QString opError;
        const bool ok = services::RemoteClient::renameEntry(conn, from, to, password, &opError);
        if (!guard) {
            return;
        }
        QMetaObject::invokeMethod(
            guard.data(),
            [guard, requestId, conn, from, to, ok, opError]() {
                if (!guard) {
                    return;
                }
                guard->endRequest();
                const QString message =
                    ok ? guard->tr("已重命名：%1 → %2").arg(baseName(from), baseName(to))
                       : guard->tr("重命名失败：%1").arg(opError);
                emit guard->transferFinished(requestId, conn.id, message, ok,
                                             ok ? QString() : opError);
            },
            Qt::QueuedConnection);
    });
    return requestId;
}

quint64 RemoteController::deleteRemoteEntries(const QString &connectionId,
                                              const QStringList &filePaths,
                                              const QStringList &dirPaths)
{
    const domain::RemoteConnection *connection = findConnection(connectionId);
    if (!connection) {
        return rejectTransfer(connectionId,
                              tr("未找到远程连接：%1").arg(connectionId.trimmed()));
    }
    QStringList files;
    QStringList dirs;
    for (const QString &raw : filePaths) {
        QString path;
        QString error;
        if (!domain::normalizeRemotePath(raw, &path, &error)) {
            return rejectTransfer(connectionId, error);
        }
        if (path == QLatin1String("/")) {
            return rejectTransfer(connectionId, tr("不能删除远程根目录"));
        }
        files.append(path);
    }
    for (const QString &raw : dirPaths) {
        QString path;
        QString error;
        if (!domain::normalizeRemotePath(raw, &path, &error)) {
            return rejectTransfer(connectionId, error);
        }
        if (path == QLatin1String("/")) {
            return rejectTransfer(connectionId, tr("不能删除远程根目录"));
        }
        dirs.append(path);
    }
    if (files.isEmpty() && dirs.isEmpty()) {
        return rejectTransfer(connectionId, tr("未选择要删除的远程项目"));
    }

    const quint64 requestId = ++m_nextRequest;
    const domain::RemoteConnection conn = *connection;
    const QString password = passwordFor(conn.id);
    beginRequest();
    QPointer<RemoteController> guard(this);
    infra::runInPool([guard, requestId, conn, files, dirs, password]() {
        int succeeded = 0;
        int failed = 0;
        QString firstError;
        auto removeOne = [&](const QString &path, bool isDir) {
            QString opError;
            if (services::RemoteClient::removeEntry(conn, path, isDir, password, &opError)) {
                ++succeeded;
            } else {
                ++failed;
                if (firstError.isEmpty()) {
                    firstError = opError;
                }
            }
        };
        for (const QString &path : files) {
            removeOne(path, false);
        }
        for (const QString &path : dirs) {
            removeOne(path, true);
        }
        if (!guard) {
            return;
        }
        QMetaObject::invokeMethod(
            guard.data(),
            [guard, requestId, conn, succeeded, failed, firstError]() {
                if (!guard) {
                    return;
                }
                guard->endRequest();
                const bool ok = failed == 0;
                const QString message =
                    ok ? guard->tr("已删除 %1 项远程项目").arg(succeeded)
                       : guard->tr("已删除 %1 项，%2 项失败：%3")
                             .arg(succeeded)
                             .arg(failed)
                             .arg(firstError);
                emit guard->transferFinished(requestId, conn.id, message, ok,
                                             ok ? QString() : firstError);
            },
            Qt::QueuedConnection);
    });
    return requestId;
}

} // namespace commands
} // namespace miaolan
