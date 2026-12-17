#include "services/lan/LanPathList.h"

#include <QDir>
#include <QDirIterator>
#include <QFileInfo>

namespace miaolan {
namespace services {
namespace lan {
namespace {

// 去掉盘符（如 C:）与首尾空白，保留中间的合法片段。
QStringList cleanSegments(const QString &raw)
{
    QString normalized = raw;
    normalized.replace(QLatin1Char('\\'), QLatin1Char('/'));
    QStringList result;
    const QStringList parts = normalized.split(QLatin1Char('/'), QString::SkipEmptyParts);
    for (const QString &part : parts) {
        if (part == QStringLiteral(".") || part == QStringLiteral("..")) {
            continue;
        }
        QString segment = part.trimmed();
        if (segment.size() == 2 && segment.at(1) == QLatin1Char(':')) {
            segment.clear(); // 盘符片段（C: / D:）直接丢弃
        }
        if (!segment.isEmpty()) {
            result.append(segment);
        }
    }
    return result;
}

} // namespace

QString safeLanRelPath(const QString &raw)
{
    const QStringList segments = cleanSegments(raw);
    if (segments.isEmpty()) {
        return QStringLiteral("未命名文件");
    }
    return segments.join(QLatin1Char('/'));
}

bool isUnsafeLanRelPath(const QString &raw)
{
    if (raw.contains(QLatin1Char('\0'))) {
        return true;
    }
    QString normalized = raw;
    normalized.replace(QLatin1Char('\\'), QLatin1Char('/'));
    // 绝对路径：以 / 开头、UNC（//）、或含盘符（X:）。
    if (normalized.startsWith(QLatin1Char('/'))) {
        return true;
    }
    const QStringList parts = normalized.split(QLatin1Char('/'), QString::KeepEmptyParts);
    for (const QString &part : parts) {
        if (part == QStringLiteral("..")) {
            return true;
        }
        if (part.size() >= 2 && part.at(1) == QLatin1Char(':')) {
            return true;
        }
    }
    return false;
}

bool isLanPathInsideInbox(const QString &inboxDir, const QString &targetPath)
{
    const QString inbox = QDir(inboxDir.isEmpty() ? QDir::homePath() : inboxDir).absolutePath();
    const QString target = QFileInfo(targetPath).absoluteFilePath();
    const QString prefix = inbox.endsWith(QLatin1Char('/')) ? inbox : inbox + QLatin1Char('/');
    // 目标必须严格位于 inbox 之下（不能等于 inbox 本身，否则会覆盖目录）。
    if (!target.startsWith(prefix, Qt::CaseSensitive)) {
        return false;
    }
    // 逐级检查 inbox → 目标父目录的每一段都不是符号链接。
    const QString relative = target.mid(prefix.size());
    const QStringList segments = relative.split(QLatin1Char('/'), QString::SkipEmptyParts);
    QString cursor = inbox;
    for (const QString &segment : segments) {
        cursor += QLatin1Char('/') + segment;
        const QFileInfo info(cursor);
        if (info.isSymLink()) {
            return false;
        }
    }
    return true;
}

QString lanResumeKey(const QString &relPath, qint64 size)
{
    return QStringLiteral("%1|%2").arg(relPath).arg(size);
}

QString lanTargetPath(const QString &inboxDir, const QString &relPath)
{
    const QString safeRel = safeLanRelPath(relPath);
    return QDir(inboxDir.isEmpty() ? QDir::homePath() : inboxDir).filePath(safeRel);
}

QString uniqueInboxPath(const QString &inboxDir, const QString &relPath)
{
    const QString target = lanTargetPath(inboxDir, relPath);
    if (!QFileInfo::exists(target)) {
        return target;
    }
    const QFileInfo info(target);
    const QString directory = info.absolutePath();
    const QString base = info.completeBaseName().isEmpty()
                             ? QStringLiteral("文件")
                             : info.completeBaseName();
    const QString suffix = info.suffix().isEmpty() ? QString() : QStringLiteral(".") + info.suffix();
    int index = 1;
    QString candidate = QDir(directory).filePath(
        QStringLiteral("%1 (%2)%3").arg(base).arg(index).arg(suffix));
    while (QFileInfo::exists(candidate) || QFileInfo::exists(candidate + QStringLiteral(".part"))) {
        ++index;
        candidate = QDir(directory).filePath(
            QStringLiteral("%1 (%2)%3").arg(base).arg(index).arg(suffix));
    }
    return candidate;
}

QStringList lanInboxCandidates(const QString &inboxDir, const QString &relPath, int maxIndex)
{
    const QString base = lanTargetPath(inboxDir, relPath);
    QStringList result;
    result.append(base);
    const QFileInfo info(base);
    const QString directory = info.absolutePath();
    const QString name = info.fileName();
    const int dot = name.lastIndexOf(QLatin1Char('.'));
    const bool hasSuffix = dot > 0;
    const QString stem = hasSuffix ? name.left(dot) : name;
    const QString suffix = hasSuffix ? name.mid(dot) : QString();
    for (int index = 1; index <= maxIndex; ++index) {
        result.append(QDir(directory).filePath(
            QStringLiteral("%1 (%2)%3").arg(stem).arg(index).arg(suffix)));
    }
    return result;
}

QVector<LanFileSpec> flattenLanPaths(const QStringList &paths)
{
    QVector<LanFileSpec> result;
    for (const QString &path : paths) {
        const QFileInfo info(path);
        // 安全闸门：不跟随符号链接（顶层即链接时 isDir/isFile 会跟随，须先拦截）。
        if (info.isSymLink()) {
            continue;
        }
        if (info.isDir()) {
            const QString rootName = info.fileName().isEmpty() ? QStringLiteral("文件夹")
                                                               : info.fileName();
            QDirIterator it(path,
                            QDir::Files | QDir::NoSymLinks | QDir::Readable,
                            QDirIterator::Subdirectories);
            int depthGuard = 0;
            while (it.hasNext() && depthGuard < 100000) {
                const QString filePath = it.next();
                ++depthGuard;
                const QFileInfo fileInfo(filePath);
                if (fileInfo.isSymLink()) {
                    continue;
                }
                const QString relative = QDir(path).relativeFilePath(filePath);
                const QString relPath = safeLanRelPath(rootName + QStringLiteral("/") + relative);
                result.append(LanFileSpec{filePath, relPath, fileInfo.size()});
            }
        } else if (info.isFile()) {
            result.append(LanFileSpec{path, safeLanRelPath(info.fileName()), info.size()});
        }
    }
    return result;
}

} // namespace lan
} // namespace services
} // namespace miaolan
