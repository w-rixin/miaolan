#include "services/filesystem/ArchiveNavigator.h"

#include "domain/NavigationHistory.h"
#include "infra/PathUtils.h"
#include "services/filesystem/ArchiveReader.h"

#include <QHash>
#include <QStringList>

namespace miaolan {
namespace services {
namespace {

QString cleanInner(const QString &raw)
{
    QStringList kept;
    const QStringList parts = raw.split(QLatin1Char('/'), QString::SkipEmptyParts);
    for (const QString &part : parts) {
        if (part == QStringLiteral(".")) {
            continue;
        }
        if (part == QStringLiteral("..")) {
            if (!kept.isEmpty()) {
                kept.removeLast();
            }
            continue;
        }
        kept.append(part);
    }
    return kept.join(QLatin1Char('/'));
}

} // namespace

bool ArchiveNavigator::isArchivePath(const QString &path)
{
    return path.startsWith(QStringLiteral("archive:"));
}

bool ArchiveNavigator::isArchiveFileName(const QString &name)
{
    return ArchiveReader::isArchiveFileName(name);
}

QString ArchiveNavigator::stripArchiveSuffix(const QString &fileName)
{
    static const QStringList kCompound = {QStringLiteral(".tar.gz"), QStringLiteral(".tar.bz2"),
                                          QStringLiteral(".tar.xz")};
    const QString lower = fileName.toLower();
    for (const QString &suffix : kCompound) {
        if (lower.endsWith(suffix) && fileName.size() > suffix.size()) {
            return fileName.left(fileName.size() - suffix.size());
        }
    }
    const int dot = fileName.lastIndexOf(QLatin1Char('.'));
    if (dot > 0 && isArchiveFileName(fileName)) {
        return fileName.left(dot);
    }
    return fileName;
}

QString ArchiveNavigator::makePath(const QString &archiveFile, const QString &innerDir)
{
    const QString cleanedFile = path::clean(archiveFile);
    if (cleanedFile.isEmpty()) {
        return QString();
    }
    return QStringLiteral("archive:") + cleanedFile + QStringLiteral("!/") + cleanInner(innerDir);
}

bool ArchiveNavigator::parsePath(const QString &pseudoPath, QString *archiveFile, QString *innerDir)
{
    if (!pseudoPath.startsWith(QStringLiteral("archive:"))) {
        return false;
    }
    const int separator = pseudoPath.indexOf(QStringLiteral("!/"), 8);
    if (separator <= 8) {
        return false;
    }
    const QString rawFile = pseudoPath.mid(8, separator - 8);
    if (!rawFile.startsWith(QLatin1Char('/'))) {
        return false;
    }
    if (archiveFile) {
        *archiveFile = path::clean(rawFile);
    }
    if (innerDir) {
        *innerDir = cleanInner(pseudoPath.mid(separator + 2));
    }
    return true;
}

QString ArchiveNavigator::parentPath(const QString &pseudoPath)
{
    QString archiveFile;
    QString inner;
    if (!parsePath(pseudoPath, &archiveFile, &inner)) {
        return QString();
    }
    if (inner.isEmpty()) {
        return domain::NavigationHistory::parentPath(archiveFile);
    }
    const int slash = inner.lastIndexOf(QLatin1Char('/'));
    if (slash <= 0) {
        return makePath(archiveFile, QString());
    }
    return makePath(archiveFile, inner.left(slash));
}

QString ArchiveNavigator::pathForEntry(const QString &archiveFile, const QString &entryPath)
{
    QString inner = entryPath;
    while (inner.endsWith(QLatin1Char('/')) && inner.size() > 1) {
        inner.chop(1);
    }
    return makePath(archiveFile, inner);
}

bool ArchiveNavigator::listDirectory(const QString &pseudoPath, QList<domain::FileEntry> *entries,
                                     QString *error)
{
    if (entries) {
        entries->clear();
    }
    QString archiveFile;
    QString inner;
    if (!parsePath(pseudoPath, &archiveFile, &inner)) {
        if (error) {
            *error = QStringLiteral("无效的压缩包路径");
        }
        return false;
    }
    QList<ArchiveEntryInfo> raw;
    if (!ArchiveReader::list(archiveFile, &raw, error)) {
        return false;
    }
    const QString prefix = inner.isEmpty() ? QString() : inner + QLatin1Char('/');
    QHash<QString, domain::FileEntry> direct;
    QStringList order;
    for (const ArchiveEntryInfo &item : raw) {
        const QString &full = item.path;
        if (!prefix.isEmpty() && !full.startsWith(prefix)) {
            continue;
        }
        const QString relative = full.mid(prefix.size());
        if (relative.isEmpty()) {
            continue;
        }
        const int slash = relative.indexOf(QLatin1Char('/'));
        const QString name = slash < 0 ? relative : relative.left(slash);
        if (name.isEmpty()) {
            continue;
        }
        const bool childIsDir = slash >= 0 || item.isDir;
        auto found = direct.find(name);
        if (found != direct.end()) {
            if (childIsDir && !found->isDir) {
                found->isDir = true;
                found->size = 0;
            }
            continue;
        }
        domain::FileEntry entry;
        entry.name = name;
        entry.isDir = childIsDir;
        entry.isHidden = name.startsWith(QLatin1Char('.'));
        entry.size = childIsDir ? 0 : item.size;
        entry.modifiedSecs = item.modifiedSecs;
        direct.insert(name, entry);
        order.append(name);
    }
    if (entries) {
        entries->reserve(order.size());
        for (const QString &name : order) {
            entries->append(direct.value(name));
        }
    }
    return true;
}

} // namespace services
} // namespace miaolan
