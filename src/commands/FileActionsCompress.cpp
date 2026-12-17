#include "commands/FileActions.h"

#include "infra/PathUtils.h"
#include "services/filesystem/ArchiveWriter.h"

#include <QFileInfo>

namespace miaolan {
namespace commands {

bool FileActions::compress(const QStringList &paths, const QString &destDir, const QString &format,
                           QString *outputArchive, QString *error,
                           const std::function<void(qint64, qint64, const QString &)> &progress,
                           const std::function<bool()> &cancelled)
{
    return compress(paths, destDir, format, -1, QString(), outputArchive, error, progress,
                    cancelled);
}

bool FileActions::compress(const QStringList &paths, const QString &destDir, const QString &format,
                           int level, const QString &password, QString *outputArchive,
                           QString *error,
                           const std::function<void(qint64, qint64, const QString &)> &progress,
                           const std::function<bool()> &cancelled)
{
    if (outputArchive) {
        outputArchive->clear();
    }
    if (error) {
        error->clear();
    }
    if (!services::ArchiveWriter::isSupportedFormat(format)) {
        if (error) {
            *error = QStringLiteral("不支持的压缩格式：%1").arg(format);
        }
        return false;
    }
    QStringList sources;
    for (const QString &raw : paths) {
        if (isArchivePseudoPath(raw)) {
            if (error) {
                *error = QStringLiteral("压缩包内项目为只读，请先解压后再压缩");
            }
            return false;
        }
        const QString cleaned = path::clean(raw);
        if (!cleaned.isEmpty() && !sources.contains(cleaned)) {
            sources.append(cleaned);
        }
    }
    if (sources.isEmpty()) {
        if (error) {
            *error = QStringLiteral("未选择要压缩的项目");
        }
        return false;
    }
    const QString targetDir = path::clean(destDir);
    if (targetDir.isEmpty()) {
        if (error) {
            *error = QStringLiteral("目标文件夹无效");
        }
        return false;
    }
    const QString suffix = format == QStringLiteral("zip")   ? QStringLiteral(".zip")
                           : format == QStringLiteral("7z")   ? QStringLiteral(".7z")
                           : format == QStringLiteral("tar.gz") ? QStringLiteral(".tar.gz")
                                                                 : QStringLiteral(".tar");
    QString base = sources.size() == 1 ? path::displayName(sources.first())
                                       : QStringLiteral("归档");
    if (base.isEmpty()) {
        base = QStringLiteral("归档");
    }
    QString candidate = path::child(targetDir, base + suffix);
    for (int index = 2; QFileInfo::exists(candidate) && index < 10000; ++index) {
        candidate = path::child(
            targetDir, QStringLiteral("%1 (%2)%3").arg(base).arg(index).arg(suffix));
    }
    if (QFileInfo::exists(candidate)) {
        if (error) {
            *error = QStringLiteral("无法生成可用的压缩包名称");
        }
        return false;
    }
    services::CompressOptions options;
    options.format = format;
    options.level = level;
    options.password = password;
    if (!services::ArchiveWriter::compress(sources, candidate, options, progress, cancelled,
                                           error)) {
        return false;
    }
    if (outputArchive) {
        *outputArchive = candidate;
    }
    return true;
}

} // namespace commands
} // namespace miaolan
