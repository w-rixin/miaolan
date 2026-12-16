#include "commands/RemoteController.h"

#include "infra/Runnable.h"
#include "services/remote/RemoteClient.h"
#include "services/settings/SettingsStore.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QMetaObject>
#include <QPointer>

namespace miaolan {
namespace commands {
namespace {

constexpr int kMaxFileNameLength = 255;

QString lastSegment(const QString &path)
{
    const int slash = path.lastIndexOf(QLatin1Char('/'));
    return slash >= 0 ? path.mid(slash + 1) : path;
}

QString transferMessage(int succeeded, int failed, const QString &firstError, bool upload)
{
    const QString verb = upload ? QCoreApplication::translate("RemoteController", "上传")
                                : QCoreApplication::translate("RemoteController", "下载");
    if (failed == 0) {
        return QCoreApplication::translate("RemoteController", "已%1 %2 个文件")
            .arg(verb)
            .arg(succeeded);
    }
    return QCoreApplication::translate("RemoteController", "已%1 %2 个文件，%3 个失败：%4")
        .arg(verb)
        .arg(succeeded)
        .arg(failed)
        .arg(firstError);
}

} // namespace

void RemoteController::beginRequest()
{
    if (m_pending++ == 0) {
        emit busyChanged(true);
    }
}

void RemoteController::endRequest()
{
    if (m_pending > 0) {
        --m_pending;
    }
    if (m_pending == 0) {
        emit busyChanged(false);
    }
}

quint64 RemoteController::listRemote(const QString &connectionId, const QString &remotePath)
{
    const quint64 requestId = ++m_nextRequest;
    const domain::RemoteConnection *connection = findConnection(connectionId);
    QString path;
    QString error;
    if (!connection) {
        error = tr("未找到远程连接：%1").arg(connectionId.trimmed());
    } else if (!domain::normalizeRemotePath(remotePath, &path, &error)) {
        // normalizeRemotePath 已写入中文错误
    }
    if (!error.isEmpty() || !connection) {
        const QString message =
            error.isEmpty() ? tr("未找到远程连接：%1").arg(connectionId.trimmed()) : error;
        const QString shownPath = remotePath.trimmed();
        QMetaObject::invokeMethod(
            this,
            [this, requestId, connectionId, shownPath, message]() {
                emit listFinished(requestId, connectionId, shownPath,
                                  QVector<domain::RemoteEntry>(), false, message);
            },
            Qt::QueuedConnection);
        return requestId;
    }

    const domain::RemoteConnection conn = *connection;
    const QString password = passwordFor(conn.id);
    beginRequest();
    QPointer<RemoteController> guard(this);
    infra::runInPool([guard, requestId, conn, path, password]() {
        QVector<domain::RemoteEntry> entries;
        QString listError;
        const bool ok = services::RemoteClient::list(conn, path, password, &entries, &listError);
        if (!guard) {
            return;
        }
        QMetaObject::invokeMethod(
            guard.data(),
            [guard, requestId, conn, path, entries, ok, listError]() {
                if (!guard) {
                    return;
                }
                guard->endRequest();
                emit guard->listFinished(requestId, conn.id, path, entries, ok, listError);
            },
            Qt::QueuedConnection);
    });
    return requestId;
}

quint64 RemoteController::downloadRemote(const QString &connectionId,
                                         const QStringList &remotePaths, const QString &localDir)
{
    const quint64 requestId = ++m_nextRequest;
    const domain::RemoteConnection *connection = findConnection(connectionId);
    QString error;
    if (!connection) {
        error = tr("未找到远程连接：%1").arg(connectionId.trimmed());
    } else if (remotePaths.isEmpty()) {
        error = tr("未选择要下载的文件");
    } else if (localDir.trimmed().isEmpty() || !QFileInfo(localDir).isDir()) {
        error = tr("本地目录不存在：%1").arg(localDir);
    }
    QStringList remoteList;
    QStringList localList;
    if (error.isEmpty()) {
        for (const QString &raw : remotePaths) {
            QString path;
            if (!domain::normalizeRemotePath(raw, &path, &error)) {
                break;
            }
            const QString name = lastSegment(path);
            if (path == QLatin1String("/") || !domain::isSafeRemoteName(name)) {
                error = tr("远程文件路径无效：%1").arg(raw);
                break;
            }
            remoteList.append(path);
            localList.append(QDir(localDir).filePath(name));
        }
    }
    if (!error.isEmpty() || !connection) {
        const QString message = error.isEmpty() ? tr("未找到远程连接") : error;
        const QString connId = connectionId;
        QMetaObject::invokeMethod(
            this,
            [this, requestId, connId, message]() {
                emit transferFinished(requestId, connId, QString(), false, message);
            },
            Qt::QueuedConnection);
        return requestId;
    }

    const domain::RemoteConnection conn = *connection;
    const QString password = passwordFor(conn.id);
    beginRequest();
    QPointer<RemoteController> guard(this);
    infra::runInPool([guard, requestId, conn, password, remoteList, localList]() {
        int succeeded = 0;
        int failed = 0;
        QString firstError;
        for (int i = 0; i < remoteList.size(); ++i) {
            QString downloadError;
            if (services::RemoteClient::download(conn, remoteList.at(i), localList.at(i), password,
                                                 &downloadError)) {
                ++succeeded;
            } else {
                ++failed;
                if (firstError.isEmpty()) {
                    firstError = downloadError;
                }
            }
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
                const QString message =
                    transferMessage(succeeded, failed, firstError, false);
                emit guard->transferFinished(requestId, conn.id, message, failed == 0,
                                             failed == 0 ? QString() : firstError);
            },
            Qt::QueuedConnection);
    });
    return requestId;
}

quint64 RemoteController::uploadRemote(const QString &connectionId, const QStringList &localPaths,
                                       const QString &remoteDir)
{
    const quint64 requestId = ++m_nextRequest;
    const domain::RemoteConnection *connection = findConnection(connectionId);
    QString error;
    QString dir;
    if (!connection) {
        error = tr("未找到远程连接：%1").arg(connectionId.trimmed());
    } else if (localPaths.isEmpty()) {
        error = tr("未选择要上传的文件");
    } else if (!domain::normalizeRemotePath(remoteDir, &dir, &error)) {
        // normalizeRemotePath 已写入中文错误
    }
    QStringList sourceList;
    QStringList targetList;
    if (error.isEmpty()) {
        for (const QString &localPath : localPaths) {
            const QFileInfo info(localPath);
            if (!info.exists() || !info.isFile()) {
                error = tr("本地文件不存在：%1").arg(localPath);
                break;
            }
            const QString name = info.fileName();
            if (!domain::isSafeRemoteName(name) || name.size() > kMaxFileNameLength) {
                error = tr("文件名无效：%1").arg(name);
                break;
            }
            const QString target = domain::joinRemotePath(dir, name);
            if (target.isEmpty()) {
                error = tr("远程目标路径无效：%1").arg(remoteDir);
                break;
            }
            sourceList.append(localPath);
            targetList.append(target);
        }
    }
    if (!error.isEmpty() || !connection) {
        const QString message = error.isEmpty() ? tr("未找到远程连接") : error;
        const QString connId = connectionId;
        QMetaObject::invokeMethod(
            this,
            [this, requestId, connId, message]() {
                emit transferFinished(requestId, connId, QString(), false, message);
            },
            Qt::QueuedConnection);
        return requestId;
    }

    const domain::RemoteConnection conn = *connection;
    const QString password = passwordFor(conn.id);
    beginRequest();
    QPointer<RemoteController> guard(this);
    infra::runInPool([guard, requestId, conn, password, sourceList, targetList]() {
        int succeeded = 0;
        int failed = 0;
        QString firstError;
        for (int i = 0; i < sourceList.size(); ++i) {
            QString uploadError;
            if (services::RemoteClient::upload(conn, sourceList.at(i), targetList.at(i), password,
                                               &uploadError)) {
                ++succeeded;
            } else {
                ++failed;
                if (firstError.isEmpty()) {
                    firstError = uploadError;
                }
            }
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
                const QString message =
                    transferMessage(succeeded, failed, firstError, true);
                emit guard->transferFinished(requestId, conn.id, message, failed == 0,
                                             failed == 0 ? QString() : firstError);
            },
            Qt::QueuedConnection);
    });
    return requestId;
}

} // namespace commands
} // namespace miaolan
