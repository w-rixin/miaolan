#include "commands/PaneController.h"

#include "domain/RemoteModels.h"
#include "infra/PathUtils.h"
#include "services/browse/MountScanner.h"
#include "services/filesystem/ArchiveNavigator.h"

#include <QDir>
#include <QFileInfo>
#include <QUrl>

namespace miaolan {
namespace commands {

QString normalizePathForPane(const QString &rawPath, const QString &baseDir)
{
    const QString home = QDir::homePath();
    QString trimmed = rawPath.trimmed();
    // 粘贴自终端/文件管理器的路径常带引号或 file:// 前缀，先剥离，
    // 否则会被当成相对路径自动拼上当前目录前缀。
    while (trimmed.size() >= 2
           && ((trimmed.startsWith(QLatin1Char('"')) && trimmed.endsWith(QLatin1Char('"')))
               || (trimmed.startsWith(QLatin1Char('\'')) && trimmed.endsWith(QLatin1Char('\''))))) {
        trimmed = trimmed.mid(1, trimmed.size() - 2).trimmed();
    }
    if (trimmed.startsWith(QStringLiteral("file://"))) {
        const QString local = QUrl(trimmed).toLocalFile();
        if (!local.isEmpty()) {
            trimmed = local;
        }
    }
    // 网络共享地址直接走 gvfs 挂载（smb://、ftp://、dav://、nfs:// 等），
    // 避免被当相对路径拼上当前目录前缀，挂载后返回可浏览的本地路径。
    static const char *const kNetworkSchemes[] = {
        "smb://", "ftp://", "sftp://", "ftps://", "dav://", "davs://",
        "http://", "https://", "nfs://", "ssh://"
    };
    for (const char *scheme : kNetworkSchemes) {
        if (trimmed.startsWith(QString::fromLatin1(scheme), Qt::CaseInsensitive)) {
            return services::MountScanner::mountNetworkLocation(trimmed);
        }
    }
    // Windows 盘符路径在 Linux 下不是绝对路径，拒绝而非拼出错误前缀。
    if (trimmed.size() >= 3 && trimmed.at(0).isLetter()
        && trimmed.at(1) == QLatin1Char(':')
        && (trimmed.at(2) == QLatin1Char('/') || trimmed.at(2) == QLatin1Char('\\'))) {
        return QString();
    }
    if (services::ArchiveNavigator::isArchivePath(trimmed)) {
        QString archiveFile;
        QString inner;
        if (!services::ArchiveNavigator::parsePath(trimmed, &archiveFile, &inner)) {
            return QString();
        }
        return services::ArchiveNavigator::makePath(archiveFile, inner);
    }
    if (domain::isRemoteTabPath(trimmed)) {
        QString connectionId;
        QString remotePath;
        if (!domain::parseRemoteTabPath(trimmed, &connectionId, &remotePath)) {
            return QString();
        }
        return domain::makeRemoteTabPath(connectionId, remotePath);
    }
    // 远程面板内输入相对路径：相对当前远程目录解析。
    if (domain::isRemoteTabPath(baseDir) && !trimmed.startsWith(QLatin1Char('/'))
        && !trimmed.startsWith(QLatin1Char('~'))) {
        QString connectionId;
        QString remotePath;
        if (domain::parseRemoteTabPath(baseDir, &connectionId, &remotePath)) {
            QString combined;
            if (domain::normalizeRemotePath(remotePath + QLatin1Char('/') + trimmed, &combined,
                                            nullptr)) {
                return domain::makeRemoteTabPath(connectionId, combined);
            }
        }
        return QString();
    }
    QString cleaned = path::clean(path::expandHome(trimmed, home));
    if (cleaned.isEmpty()) {
        return QString();
    }
    if (!QDir::isAbsolutePath(cleaned)) {
        cleaned = path::clean(path::child(baseDir, cleaned));
    }
    // 本地压缩包文件：进入只读浏览伪路径（列表由 DirectoryLoader 映射包内条目）。
    if (services::ArchiveNavigator::isArchiveFileName(path::displayName(cleaned))) {
        const QFileInfo info(cleaned);
        if (info.exists() && info.isFile()) {
            return services::ArchiveNavigator::makePath(cleaned, QString());
        }
    }
    return cleaned;
}

} // namespace commands
} // namespace miaolan
