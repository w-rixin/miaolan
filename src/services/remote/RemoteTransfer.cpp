#include "services/remote/RemoteTransfer.h"

#include <QDir>
#include <QFileInfo>
#include <QStringList>

#include <algorithm>

namespace miaolan {
namespace services {
namespace {

constexpr int kMaxFileNameLength = 255;

QString lastSegment(const QString &path)
{
    const int slash = path.lastIndexOf(QLatin1Char('/'));
    return slash >= 0 ? path.mid(slash + 1) : path;
}

void recordFailure(RemoteTransferReport *report, const QString &error)
{
    if (!report) {
        return;
    }
    ++report->failed;
    if (report->firstError.isEmpty()) {
        report->firstError = error;
    }
}

void setError(QString *error, const QString &message)
{
    if (error) {
        *error = message;
    }
}

// 把当前文件进度包装成带标签的传输进度回调。
RemoteProgressFn labeledProgress(const RemoteTransferProgressFn &progress, const QString &label)
{
    if (!progress) {
        return RemoteProgressFn();
    }
    return [progress, label](qint64 done, qint64 total) { progress(done, total, label); };
}

void downloadDirectory(const domain::RemoteConnection &connection, const QString &password,
                       const QString &remoteDir, const QString &localDir, int depth, bool resume,
                       const RemoteTransferProgressFn &progress, RemoteTransferReport *report,
                       const RemoteTransferOps &ops, const QString &labelPrefix);

void uploadDirectory(const domain::RemoteConnection &connection, const QString &password,
                     const QString &localDir, const QString &remoteDir, int depth, bool resume,
                     const RemoteTransferProgressFn &progress, RemoteTransferReport *report,
                     const RemoteTransferOps &ops, const QString &labelPrefix);

void downloadDirectory(const domain::RemoteConnection &connection, const QString &password,
                       const QString &remoteDir, const QString &localDir, int depth, bool resume,
                       const RemoteTransferProgressFn &progress, RemoteTransferReport *report,
                       const RemoteTransferOps &ops, const QString &labelPrefix)
{
    if (depth > RemoteTransfer::kMaxDepth) {
        recordFailure(report, QStringLiteral("远程目录层级过深：%1").arg(remoteDir));
        return;
    }
    if (!QDir().mkpath(localDir)) {
        recordFailure(report, QStringLiteral("无法创建本地目录：%1").arg(localDir));
        return;
    }
    if (report) {
        ++report->directories;
    }
    QVector<domain::RemoteEntry> entries;
    QString error;
    if (!ops.list(connection, remoteDir, password, &entries, &error)) {
        recordFailure(report, error.isEmpty() ? QStringLiteral("无法读取远程目录：%1").arg(remoteDir)
                                              : error);
        return;
    }
    std::sort(entries.begin(), entries.end(),
              [](const domain::RemoteEntry &a, const domain::RemoteEntry &b) {
                  return a.name < b.name;
              });
    for (const domain::RemoteEntry &entry : entries) {
        if (!domain::isSafeRemoteName(entry.name)) {
            continue;
        }
        const QString remoteChild = domain::joinRemotePath(remoteDir, entry.name);
        if (remoteChild.isEmpty()) {
            continue;
        }
        const QString localChild = QDir(localDir).filePath(entry.name);
        const QString label =
            labelPrefix.isEmpty() ? entry.name : labelPrefix + QLatin1Char('/') + entry.name;
        if (entry.isDir) {
            downloadDirectory(connection, password, remoteChild, localChild, depth + 1, resume,
                              progress, report, ops, label);
            continue;
        }
        QString downloadError;
        if (ops.download(connection, remoteChild, localChild, password, resume,
                         labeledProgress(progress, label), &downloadError)) {
            if (report) {
                ++report->files;
            }
        } else {
            recordFailure(report, downloadError.isEmpty()
                                      ? QStringLiteral("下载失败：%1").arg(remoteChild)
                                      : downloadError);
        }
    }
}

void uploadDirectory(const domain::RemoteConnection &connection, const QString &password,
                     const QString &localDir, const QString &remoteDir, int depth, bool resume,
                     const RemoteTransferProgressFn &progress, RemoteTransferReport *report,
                     const RemoteTransferOps &ops, const QString &labelPrefix)
{
    if (depth > RemoteTransfer::kMaxDepth) {
        recordFailure(report, QStringLiteral("本地目录层级过深：%1").arg(localDir));
        return;
    }
    QString mkdirError;
    if (!ops.makeDirectory(connection, remoteDir, password, &mkdirError)) {
        recordFailure(report, mkdirError.isEmpty()
                                  ? QStringLiteral("无法创建远程目录：%1").arg(remoteDir)
                                  : mkdirError);
        return;
    }
    if (report) {
        ++report->directories;
    }
    const QDir dir(localDir);
    const QFileInfoList infos =
        dir.entryInfoList(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden | QDir::System,
                          QDir::Name);
    for (const QFileInfo &info : infos) {
        const QString name = info.fileName();
        if (!domain::isSafeRemoteName(name) || name.size() > kMaxFileNameLength) {
            recordFailure(report, QStringLiteral("文件名无效：%1").arg(name));
            continue;
        }
        const QString remoteChild = domain::joinRemotePath(remoteDir, name);
        if (remoteChild.isEmpty()) {
            continue;
        }
        const QString label =
            labelPrefix.isEmpty() ? name : labelPrefix + QLatin1Char('/') + name;
        if (info.isDir() && !info.isSymLink()) {
            uploadDirectory(connection, password, info.absoluteFilePath(), remoteChild, depth + 1,
                            resume, progress, report, ops, label);
            continue;
        }
        QString uploadError;
        if (ops.upload(connection, info.absoluteFilePath(), remoteChild, password, resume,
                       labeledProgress(progress, label), &uploadError)) {
            if (report) {
                ++report->files;
            }
        } else {
            recordFailure(report, uploadError.isEmpty()
                                      ? QStringLiteral("上传失败：%1").arg(remoteChild)
                                      : uploadError);
        }
    }
}

} // namespace

RemoteTransferOps RemoteTransferOps::defaults()
{
    RemoteTransferOps ops;
    ops.list = [](const domain::RemoteConnection &connection, const QString &path,
                  const QString &password, QVector<domain::RemoteEntry> *out, QString *error) {
        return RemoteClient::list(connection, path, password, out, error);
    };
    ops.download = [](const domain::RemoteConnection &connection, const QString &remotePath,
                      const QString &localPath, const QString &password, bool resume,
                      const RemoteProgressFn &progress, QString *error) {
        return RemoteClient::download(connection, remotePath, localPath, password, error, resume,
                                      progress);
    };
    ops.upload = [](const domain::RemoteConnection &connection, const QString &localPath,
                    const QString &remotePath, const QString &password, bool resume,
                    const RemoteProgressFn &progress, QString *error) {
        return RemoteClient::upload(connection, localPath, remotePath, password, error, resume,
                                    progress);
    };
    ops.makeDirectory = [](const domain::RemoteConnection &connection, const QString &path,
                           const QString &password, QString *error) {
        return RemoteClient::makeDirectory(connection, path, password, error);
    };
    return ops;
}

bool RemoteTransfer::lookup(const domain::RemoteConnection &connection, const QString &password,
                            const QString &remotePath, const RemoteTransferOps &ops,
                            domain::RemoteEntry *entry, bool *found, QString *error)
{
    if (entry) {
        *entry = domain::RemoteEntry();
    }
    if (found) {
        *found = false;
    }
    QString path;
    if (!domain::normalizeRemotePath(remotePath, &path, error)) {
        return false;
    }
    if (path == QLatin1String("/")) {
        // 根目录固定视为目录，无需列父目录。
        if (found) {
            *found = true;
        }
        if (entry) {
            entry->name = QStringLiteral("/");
            entry->isDir = true;
        }
        return true;
    }
    const QString parent = domain::parentRemotePath(path);
    QVector<domain::RemoteEntry> entries;
    QString listError;
    if (!ops.list(connection, parent, password, &entries, &listError)) {
        setError(error, listError.isEmpty() ? QStringLiteral("无法读取远程目录：%1").arg(parent)
                                            : listError);
        return false;
    }
    const QString name = lastSegment(path);
    for (const domain::RemoteEntry &item : entries) {
        if (item.name == name) {
            if (found) {
                *found = true;
            }
            if (entry) {
                *entry = item;
            }
            break;
        }
    }
    if (error) {
        error->clear();
    }
    return true;
}

bool RemoteTransfer::download(const domain::RemoteConnection &connection, const QString &password,
                              const QString &remotePath, const QString &localDir, bool resume,
                              const RemoteTransferProgressFn &progress,
                              RemoteTransferReport *report, const RemoteTransferOps &ops)
{
    RemoteTransferReport localReport;
    if (!report) {
        report = &localReport;
    }
    const int failedBefore = report->failed;
    QString path;
    QString error;
    if (!domain::normalizeRemotePath(remotePath, &path, &error)) {
        recordFailure(report, error);
        return false;
    }
    const QString name = lastSegment(path);
    if (path == QLatin1String("/") || !domain::isSafeRemoteName(name)) {
        recordFailure(report, QStringLiteral("远程路径无效：%1").arg(remotePath));
        return false;
    }
    if (localDir.trimmed().isEmpty() || !QFileInfo(localDir).isDir()) {
        recordFailure(report, QStringLiteral("本地目录不存在：%1").arg(localDir));
        return false;
    }
    domain::RemoteEntry entry;
    bool found = false;
    if (!lookup(connection, password, path, ops, &entry, &found, &error)) {
        recordFailure(report, error);
        return false;
    }
    if (found && entry.isDir) {
        downloadDirectory(connection, password, path, QDir(localDir).filePath(name), 0, resume,
                          progress, report, ops, name);
    } else {
        const QString localPath = QDir(localDir).filePath(name);
        QString downloadError;
        if (ops.download(connection, path, localPath, password, resume,
                         labeledProgress(progress, name), &downloadError)) {
            ++report->files;
        } else {
            recordFailure(report, downloadError.isEmpty()
                                      ? QStringLiteral("下载失败：%1").arg(path)
                                      : downloadError);
        }
    }
    return report->failed == failedBefore;
}

bool RemoteTransfer::upload(const domain::RemoteConnection &connection, const QString &password,
                            const QString &localPath, const QString &remoteDir, bool resume,
                            const RemoteTransferProgressFn &progress, RemoteTransferReport *report,
                            const RemoteTransferOps &ops)
{
    RemoteTransferReport localReport;
    if (!report) {
        report = &localReport;
    }
    const int failedBefore = report->failed;
    const QFileInfo info(localPath);
    if (!info.exists()) {
        recordFailure(report, QStringLiteral("本地文件不存在：%1").arg(localPath));
        return false;
    }
    QString dir;
    QString error;
    if (!domain::normalizeRemotePath(remoteDir, &dir, &error)) {
        recordFailure(report, error);
        return false;
    }
    const QString name = info.fileName();
    if (!domain::isSafeRemoteName(name) || name.size() > kMaxFileNameLength) {
        recordFailure(report, QStringLiteral("文件名无效：%1").arg(name));
        return false;
    }
    const QString target = domain::joinRemotePath(dir, name);
    if (target.isEmpty()) {
        recordFailure(report, QStringLiteral("远程目标路径无效：%1").arg(remoteDir));
        return false;
    }
    if (info.isDir() && !info.isSymLink()) {
        uploadDirectory(connection, password, localPath, target, 0, resume, progress, report, ops,
                        name);
    } else {
        QString uploadError;
        if (ops.upload(connection, localPath, target, password, resume,
                       labeledProgress(progress, name), &uploadError)) {
            ++report->files;
        } else {
            recordFailure(report, uploadError.isEmpty()
                                      ? QStringLiteral("上传失败：%1").arg(target)
                                      : uploadError);
        }
    }
    return report->failed == failedBefore;
}

} // namespace services
} // namespace miaolan
