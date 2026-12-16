#include "commands/RemoteController.h"

#include "infra/Runnable.h"
#include "services/remote/RemoteTransfer.h"
#include "services/settings/SettingsStore.h"

#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QMetaObject>
#include <QPointer>
#include <QTemporaryDir>

#include <memory>

namespace miaolan {
namespace commands {
namespace {

QString baseName(const QString &path)
{
    const int slash = path.lastIndexOf(QLatin1Char('/'));
    return slash >= 0 ? path.mid(slash + 1) : path;
}

QString copyMessage(int files, int dirs, int failed, const QString &firstError)
{
    if (failed == 0) {
        if (dirs > 0) {
            return QCoreApplication::translate("RemoteController", "已复制 %1 个文件，%2 个文件夹")
                .arg(files)
                .arg(dirs);
        }
        return QCoreApplication::translate("RemoteController", "已复制 %1 个文件").arg(files);
    }
    return QCoreApplication::translate("RemoteController", "已复制 %1 个文件，%2 个失败：%3")
        .arg(files)
        .arg(failed)
        .arg(firstError);
}

services::RemoteTransferProgressFn copyProgress(QPointer<RemoteController> guard,
                                                quint64 requestId, const QString &connectionId)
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

quint64 RemoteController::copyRemoteEntries(const QString &sourceConnectionId,
                                            const QStringList &remotePaths,
                                            const QString &destConnectionId,
                                            const QString &destDir)
{
    const quint64 requestId = ++m_nextRequest;
    const domain::RemoteConnection *source = findConnection(sourceConnectionId);
    const domain::RemoteConnection *dest = findConnection(destConnectionId);
    QString error;
    QString dir;
    if (!source) {
        error = tr("未找到源远程连接：%1").arg(sourceConnectionId.trimmed());
    } else if (!dest) {
        error = tr("未找到目标远程连接：%1").arg(destConnectionId.trimmed());
    } else if (remotePaths.isEmpty()) {
        error = tr("未选择要复制的项目");
    } else if (!domain::normalizeRemotePath(destDir, &dir, &error)) {
        // normalizeRemotePath 已写入中文错误
    }
    QStringList paths;
    if (error.isEmpty()) {
        for (const QString &raw : remotePaths) {
            QString path;
            if (!domain::normalizeRemotePath(raw, &path, &error)) {
                break;
            }
            if (path == QLatin1String("/") || !domain::isSafeRemoteName(baseName(path))) {
                error = tr("远程路径无效：%1").arg(raw);
                break;
            }
            paths.append(path);
        }
    }
    if (!error.isEmpty() || !source || !dest) {
        const QString message = error.isEmpty() ? tr("远程复制参数无效") : error;
        const QString shownConn = destConnectionId;
        QMetaObject::invokeMethod(
            this,
            [this, requestId, shownConn, message]() {
                emit transferFinished(requestId, shownConn, QString(), false, message);
            },
            Qt::QueuedConnection);
        return requestId;
    }

    const domain::RemoteConnection srcConn = *source;
    const domain::RemoteConnection dstConn = *dest;
    const QString srcPassword = passwordFor(srcConn.id);
    const QString dstPassword = passwordFor(dstConn.id);
    beginRequest();
    QPointer<RemoteController> guard(this);
    const services::RemoteTransferProgressFn progress =
        copyProgress(guard, requestId, dstConn.id);
    infra::runInPool([guard, requestId, srcConn, dstConn, srcPassword, dstPassword, paths, dir,
                      progress]() {
        services::RemoteTransferReport report;
        QString fatal;
        QTemporaryDir temp;
        if (!temp.isValid()) {
            fatal = QCoreApplication::translate("RemoteController", "无法创建临时目录");
        } else {
            for (const QString &remotePath : paths) {
                const bool downloaded = services::RemoteTransfer::download(
                    srcConn, srcPassword, remotePath, temp.path(), false, progress, &report);
                if (!downloaded) {
                    continue;
                }
                const QString localPath = QDir(temp.path()).filePath(baseName(remotePath));
                services::RemoteTransfer::upload(dstConn, dstPassword, localPath, dir, false,
                                                 progress, &report);
            }
        }
        if (!guard) {
            return;
        }
        QMetaObject::invokeMethod(
            guard.data(),
            [guard, requestId, dstConn, report, fatal]() {
                if (!guard) {
                    return;
                }
                guard->endRequest();
                const bool ok = fatal.isEmpty() && report.failed == 0;
                const QString message =
                    fatal.isEmpty()
                        ? copyMessage(report.files, report.directories, report.failed,
                                      report.firstError)
                        : fatal;
                const QString firstError =
                    !fatal.isEmpty() ? fatal
                                     : (report.failed > 0 ? report.firstError : QString());
                emit guard->transferFinished(requestId, dstConn.id, message, ok,
                                             ok ? QString() : firstError);
            },
            Qt::QueuedConnection);
    });
    return requestId;
}

} // namespace commands
} // namespace miaolan
