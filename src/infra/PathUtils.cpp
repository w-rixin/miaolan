#include "infra/PathUtils.h"

#include "domain/RemoteModels.h"

#include <QDir>
#include <QStringList>

namespace miaolan {
namespace path {
namespace {

// 压缩包伪路径语法：archive:<本地压缩包绝对路径>!/<包内相对目录>（根目录 inner 为空）。
bool splitArchivePath(const QString &raw, QString *filePath, QString *innerDir)
{
    if (!raw.startsWith(QStringLiteral("archive:"))) {
        return false;
    }
    const int separator = raw.indexOf(QStringLiteral("!/"), 8);
    if (separator <= 8) {
        return false;
    }
    const QString rawFile = raw.mid(8, separator - 8);
    if (!rawFile.startsWith(QLatin1Char('/'))) {
        return false;
    }
    QStringList kept;
    const QStringList parts = raw.mid(separator + 2).split(QLatin1Char('/'), QString::SkipEmptyParts);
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
    if (filePath) {
        *filePath = QDir::cleanPath(rawFile);
    }
    if (innerDir) {
        *innerDir = kept.join(QLatin1Char('/'));
    }
    return true;
}

} // namespace

QString clean(const QString &raw)
{
    if (raw.isEmpty()) {
        return raw;
    }
    if (domain::isRemoteTabPath(raw)) {
        QString connectionId;
        QString remotePath;
        if (domain::parseRemoteTabPath(raw, &connectionId, &remotePath)) {
            const QString canonical = domain::makeRemoteTabPath(connectionId, remotePath);
            if (!canonical.isEmpty()) {
                return canonical;
            }
        }
        return raw;
    }
    QString archiveFile;
    QString inner;
    if (splitArchivePath(raw, &archiveFile, &inner)) {
        return QStringLiteral("archive:") + archiveFile + QStringLiteral("!/") + inner;
    }
    QString cleaned = QDir::cleanPath(raw);
    if (cleaned.size() > 1 && cleaned.endsWith(QLatin1Char('/'))) {
        cleaned.chop(1);
    }
    return cleaned;
}

QString abbreviateHome(const QString &path, const QString &home)
{
    if (path.isEmpty() || home.isEmpty()) {
        return clean(path);
    }
    const QString cleanedPath = clean(path);
    const QString cleanedHome = clean(home);
    if (cleanedPath == cleanedHome) {
        return QStringLiteral("~");
    }
    if (cleanedPath.startsWith(cleanedHome + QLatin1Char('/'))) {
        return QStringLiteral("~") + cleanedPath.mid(cleanedHome.size());
    }
    return cleanedPath;
}

QString expandHome(const QString &path, const QString &home)
{
    if (path == QStringLiteral("~")) {
        return clean(home);
    }
    if (path.startsWith(QStringLiteral("~/"))) {
        return clean(home + path.mid(1));
    }
    return clean(path);
}

QString child(const QString &dir, const QString &name)
{
    if (dir.isEmpty()) {
        return clean(name);
    }
    if (name.isEmpty()) {
        return clean(dir);
    }
    if (dir == QStringLiteral("/")) {
        return clean(QStringLiteral("/") + name);
    }
    return clean(dir + QLatin1Char('/') + name);
}

QString displayName(const QString &path)
{
    if (domain::isRemoteTabPath(path)) {
        QString connectionId;
        QString remotePath;
        if (domain::parseRemoteTabPath(path, &connectionId, &remotePath)) {
            if (remotePath == QStringLiteral("/")) {
                return connectionId;
            }
            const int slash = remotePath.lastIndexOf(QLatin1Char('/'));
            return slash < 0 ? remotePath : remotePath.mid(slash + 1);
        }
        return path;
    }
    QString archiveFile;
    QString inner;
    if (splitArchivePath(path, &archiveFile, &inner)) {
        if (inner.isEmpty()) {
            return displayName(archiveFile);
        }
        const int innerSlash = inner.lastIndexOf(QLatin1Char('/'));
        return innerSlash < 0 ? inner : inner.mid(innerSlash + 1);
    }
    const QString cleaned = clean(path);
    if (cleaned.isEmpty()) {
        return QString();
    }
    if (cleaned == QStringLiteral("/")) {
        return cleaned;
    }
    const int slash = cleaned.lastIndexOf(QLatin1Char('/'));
    if (slash < 0) {
        return cleaned;
    }
    return cleaned.mid(slash + 1);
}

QString parent(const QString &path)
{
    const QString cleaned = clean(path);
    const int slash = cleaned.lastIndexOf(QLatin1Char('/'));
    if (slash < 0) {
        return QString();
    }
    if (slash == 0) {
        return QStringLiteral("/");
    }
    return cleaned.left(slash);
}

} // namespace path
} // namespace miaolan
