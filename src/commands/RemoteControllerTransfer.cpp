#include "commands/RemoteController.h"

#include "infra/Runnable.h"
#include "services/remote/RemoteClient.h"
#include "services/remote/RemoteTransfer.h"
#include "services/settings/SettingsStore.h"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QMetaObject>
#include <QPointer>

#include <memory>

namespace miaolan {
namespace commands {
namespace {

constexpr int kMaxFileNameLength = 255;

QString lastSegment(const QString &path)
{
    const int slash = path.lastIndexOf(QLatin1Char('/'));
    return slash >= 0 ? path.mid(slash + 1) : path;
}

QString transferMessage(int files, int dirs, int failed, const QString &firstError, bool upload)
{
    const QString verb = upload ? QCoreApplication::translate("RemoteController", "上传")
                                : QCoreApplication::translate("RemoteController", "下载");
    if (failed == 0) {
        if (dirs > 0) {
            return QCoreApplication::translate("RemoteController", "已%1 %2 个文件，%3 个文件夹")
                .arg(verb)
                .arg(files)
                .arg(dirs);
        }
        return QCoreApplication::translate("RemoteController", "已%1 %2 个文件")
            .arg(verb)
            .arg(files);
    }
    return QCoreApplication::translate("RemoteController", "已%1 %2 个文件，%3 个失败：%4")
        .arg(verb)
        .arg(files)
        .arg(failed)
        .arg(firstError);
}

// 生成节流后的进度回调：由工作线程调用，经队列回到主线程发信号。
services::RemoteTransferProgressFn throttledProgress(QPointer<RemoteController> guard,
                                                      quint64 requestId,
                                                      const QString &connectionId)
{
    auto timer = std::make_shared<QElapsedTimer>();
    timer->start();
    return [guard, requestId, connectionId, timer](qint64 done, qint64 total,
                                                   const QString &label) {
        if (!guard) {
            return;
        }
        if (total > 0 && done < total && timer->elapsed() < 120) {
            return;
        }
        timer->restart();
        QMetaObject::invokeMethod(
            guard.data(),
            [guard, requestId, connectionId, label, done, total]() {
                if (guard) {
                    emit guard->transferProgress(requestId, connectionId, label, done, total);
                }
            },
            Qt::QueuedConnection);
    };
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
    const services::RemoteTransferProgressFn progress =
        throttledProgress(guard, requestId, conn.id);
    infra::runInPool([guard, requestId, conn, password, remoteList, localDir, progress]() {
        services::RemoteTransferReport report;
        for (const QString &remotePath : remoteList) {
            services::RemoteTransfer::download(conn, password, remotePath, localDir, true,
                                               progress, &report);
        }
        if (!guard) {
            return;
        }
        QMetaObject::invokeMethod(
            guard.data(),
            [guard, requestId, conn, report]() {
                if (!guard) {
                    return;
                }
                guard->endRequest();
                const bool ok = report.failed == 0;
                const QString message =
                    transferMessage(report.files, report.directories, report.failed,
                                    report.firstError, false);
                emit guard->transferFinished(requestId, conn.id, message, ok,
                                             ok ? QString() : report.firstError);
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
    if (error.isEmpty()) {
        for (const QString &localPath : localPaths) {
            const QFileInfo info(localPath);
            if (!info.exists()) {
                error = tr("本地文件不存在：%1").arg(localPath);
                break;
            }
            const QString name = info.fileName();
            if (!domain::isSafeRemoteName(name) || name.size() > kMaxFileNameLength) {
                error = tr("文件名无效：%1").arg(name);
                break;
            }
            sourceList.append(localPath);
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
    const services::RemoteTransferProgressFn progress =
        throttledProgress(guard, requestId, conn.id);
    infra::runInPool([guard, requestId, conn, password, sourceList, dir, progress]() {
        services::RemoteTransferReport report;
        for (const QString &localPath : sourceList) {
            services::RemoteTransfer::upload(conn, password, localPath, dir, true, progress,
                                             &report);
        }
        if (!guard) {
            return;
        }
        QMetaObject::invokeMethod(
            guard.data(),
            [guard, requestId, conn, report]() {
                if (!guard) {
                    return;
                }
                guard->endRequest();
                const bool ok = report.failed == 0;
                const QString message =
                    transferMessage(report.files, report.directories, report.failed,
                                    report.firstError, true);
                emit guard->transferFinished(requestId, conn.id, message, ok,
                                             ok ? QString() : report.firstError);
            },
            Qt::QueuedConnection);
    });
    return requestId;
}

} // namespace commands
} // namespace miaolan
