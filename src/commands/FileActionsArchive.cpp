#include "commands/FileActions.h"

#include "infra/PathUtils.h"
#include "services/filesystem/ArchiveNavigator.h"
#include "services/filesystem/ArchiveReader.h"
#include "services/operations/OperationEngine.h"

#include <QFileInfo>

namespace miaolan {
namespace commands {

bool FileActions::isArchivePseudoPath(const QString &path)
{
    return services::ArchiveNavigator::isArchivePath(path);
}

bool FileActions::isArchiveFilePath(const QString &path)
{
    if (path.isEmpty() || isArchivePseudoPath(path)) {
        return false;
    }
    if (!services::ArchiveNavigator::isArchiveFileName(path::displayName(path))) {
        return false;
    }
    const QFileInfo info(path);
    return info.exists() && info.isFile();
}

QString FileActions::archiveFolderName(const QString &archivePath)
{
    return services::ArchiveNavigator::stripArchiveSuffix(path::displayName(archivePath));
}

QString FileActions::archiveParentDir(const QString &pseudoPath)
{
    QString archiveFile;
    QString inner;
    if (!services::ArchiveNavigator::parsePath(pseudoPath, &archiveFile, &inner)) {
        return QString();
    }
    const int slash = archiveFile.lastIndexOf(QLatin1Char('/'));
    if (slash <= 0) {
        return QStringLiteral("/");
    }
    return archiveFile.left(slash);
}

bool FileActions::isArchiveDirectory(const QString &pseudoPath) const
{
    QString archiveFile;
    QString inner;
    if (!services::ArchiveNavigator::parsePath(pseudoPath, &archiveFile, &inner)) {
        return false;
    }
    if (inner.isEmpty()) {
        return true;
    }
    QList<services::ArchiveEntryInfo> entries;
    QString error;
    if (!services::ArchiveReader::list(archiveFile, &entries, &error)) {
        return false;
    }
    const QString prefix = inner + QLatin1Char('/');
    for (const services::ArchiveEntryInfo &entry : entries) {
        if (entry.path == inner) {
            return entry.isDir;
        }
        if (entry.path.startsWith(prefix)) {
            return true;
        }
    }
    return false;
}

void FileActions::extractArchive(const QString &archivePath, const QString &destDir,
                                 const QString &subfolderName)
{
    if (m_engine) {
        m_engine->extractArchive(archivePath, destDir, subfolderName);
    }
}

} // namespace commands
} // namespace miaolan
