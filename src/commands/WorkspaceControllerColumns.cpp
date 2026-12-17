#include "commands/WorkspaceController.h"

#include "domain/ColumnEntry.h"
#include "infra/PathUtils.h"
#include "services/filesystem/ArchiveNavigator.h"

#include <QDateTime>
#include <QDir>
#include <QFileInfoList>

namespace miaolan {
namespace commands {
namespace {

// 由父目录完整路径与子项名得到子项完整路径（兼容 archive: 伪路径）。
QString childEntryPath(const QString &parent, const QString &name)
{
    QString archiveFile;
    QString inner;
    if (services::ArchiveNavigator::parsePath(parent, &archiveFile, &inner)) {
        const QString childInner = inner.isEmpty() ? name : inner + QLatin1Char('/') + name;
        return services::ArchiveNavigator::makePath(archiveFile, childInner);
    }
    return path::child(parent, name);
}

} // namespace

QList<domain::ColumnEntry> WorkspaceController::directoryEntries(const QString &path) const
{
    QList<domain::ColumnEntry> result;
    if (path.isEmpty()) {
        return result;
    }
    QList<domain::FileEntry> entries;
    // 压缩包伪路径：交给 ArchiveNavigator 解析出当前层的直接子项。
    if (services::ArchiveNavigator::isArchivePath(path)) {
        QString error;
        services::ArchiveNavigator::listDirectory(path, &entries, &error);
    } else {
        QDir dir(path);
        if (!dir.exists()) {
            return result;
        }
        dir.setFilter(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden | QDir::System);
        dir.setSorting(QDir::DirsFirst | QDir::Name | QDir::IgnoreCase);
        const QFileInfoList infos = dir.entryInfoList();
        entries.reserve(infos.size());
        for (const QFileInfo &info : infos) {
            domain::FileEntry entry;
            entry.name = info.fileName();
            entry.isDir = info.isDir();
            entry.isSymlink = info.isSymLink();
            entry.isHidden = info.fileName().startsWith(QLatin1Char('.'));
            entry.size = info.isDir() ? 0 : info.size();
            entry.modifiedSecs = static_cast<qint64>(info.lastModified().toSecsSinceEpoch());
            entries.append(entry);
        }
    }
    result.reserve(entries.size());
    for (const domain::FileEntry &entry : entries) {
        domain::ColumnEntry columnEntry;
        columnEntry.entry = entry;
        columnEntry.path = childEntryPath(path, entry.name);
        result.append(columnEntry);
    }
    return result;
}

} // namespace commands
} // namespace miaolan
