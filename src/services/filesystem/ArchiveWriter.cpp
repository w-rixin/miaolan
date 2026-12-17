#include "services/filesystem/ArchiveWriter.h"

#include "infra/PathUtils.h"

#include <QByteArray>
#include <QDir>
#include <QFile>
#include <QFileInfo>

#include <archive.h>
#include <archive_entry.h>
#include <cerrno>
#include <cstring>
#include <sys/stat.h>

namespace miaolan {
namespace services {
namespace {

struct PlannedEntry {
    QString diskPath;
    QString archiveName; // 目录以 '/' 结尾
    bool isDir = false;
    qint64 size = 0;
    time_t mtime = 0;
    mode_t mode = 0644;
};

bool collectEntries(const QString &diskPath, const QString &archiveName, QList<PlannedEntry> *out,
                    qint64 *totalBytes, QString *error)
{
    const QByteArray encoded = QFile::encodeName(diskPath);
    struct stat info;
    if (::lstat(encoded.constData(), &info) != 0) {
        if (error) {
            *error = QStringLiteral("无法读取 %1：%2")
                         .arg(diskPath, QString::fromLocal8Bit(std::strerror(errno)));
        }
        return false;
    }
    if (S_ISLNK(info.st_mode) || (!S_ISDIR(info.st_mode) && !S_ISREG(info.st_mode))) {
        return true; // 跳过符号链接与特殊文件
    }
    PlannedEntry planned;
    planned.diskPath = diskPath;
    planned.archiveName = archiveName;
    planned.isDir = S_ISDIR(info.st_mode);
    planned.size = planned.isDir ? 0 : static_cast<qint64>(info.st_size);
    planned.mtime = info.st_mtime;
    planned.mode = static_cast<mode_t>(info.st_mode & 0777);
    if (planned.isDir) {
        planned.archiveName += QLatin1Char('/');
        out->append(planned);
        const QDir dir(diskPath);
        const QFileInfoList children =
            dir.entryInfoList(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden
                                  | QDir::System,
                              QDir::Name);
        for (const QFileInfo &child : children) {
            const QString childName = archiveName + QLatin1Char('/') + child.fileName();
            if (!collectEntries(child.absoluteFilePath(), childName, out, totalBytes, error)) {
                return false;
            }
        }
        return true;
    }
    *totalBytes += planned.size;
    out->append(planned);
    return true;
}

} // namespace

bool ArchiveWriter::isSupportedFormat(const QString &format)
{
    return format == QStringLiteral("zip") || format == QStringLiteral("7z")
           || format == QStringLiteral("tar.gz") || format == QStringLiteral("tar");
}

bool ArchiveWriter::compress(const QStringList &sources, const QString &archivePath,
                             const QString &format,
                             const std::function<void(qint64, qint64, const QString &)> &progress,
                             const std::function<bool()> &cancelled, QString *error)
{
    CompressOptions options;
    options.format = format;
    return compress(sources, archivePath, options, progress, cancelled, error);
}

bool ArchiveWriter::compress(const QStringList &sources, const QString &archivePath,
                             const CompressOptions &options,
                             const std::function<void(qint64, qint64, const QString &)> &progress,
                             const std::function<bool()> &cancelled, QString *error)
{
    const QString format = options.format;
    if (!isSupportedFormat(format)) {
        if (error) {
            *error = QStringLiteral("不支持的压缩格式：%1").arg(format);
        }
        return false;
    }
    if (sources.isEmpty()) {
        if (error) {
            *error = QStringLiteral("未选择要压缩的项目");
        }
        return false;
    }
    QList<PlannedEntry> entries;
    qint64 totalBytes = 0;
    for (const QString &raw : sources) {
        const QString cleaned = path::clean(raw);
        if (cleaned.isEmpty()) {
            continue;
        }
        const QString baseName = path::displayName(cleaned);
        if (baseName.isEmpty()) {
            continue;
        }
        if (!collectEntries(cleaned, baseName, &entries, &totalBytes, error)) {
            return false;
        }
    }
    if (entries.isEmpty()) {
        if (error) {
            *error = QStringLiteral("没有可压缩的内容");
        }
        return false;
    }

    struct archive *handle = archive_write_new();
    if (!handle) {
        if (error) {
            *error = QStringLiteral("无法初始化压缩包写入器");
        }
        return false;
    }
    bool compressed = false;
    if (format == QStringLiteral("zip")) {
        archive_write_set_format_zip(handle);
        compressed = true;
    } else if (format == QStringLiteral("7z")) {
        // 按名称设置格式，避免对具体 libarchive 版本符号的直接链接依赖。
        if (archive_write_set_format_by_name(handle, "7zip") != ARCHIVE_OK) {
            if (error) {
                *error = QStringLiteral("当前 libarchive 版本不支持写入 7z，请改用 zip");
            }
            archive_write_free(handle);
            return false;
        }
        compressed = true;
    } else {
        archive_write_set_format_pax_restricted(handle);
        if (format == QStringLiteral("tar.gz")) {
            archive_write_add_filter_gzip(handle);
            compressed = true;
        }
    }
    // 压缩级别 0-9 映射到 libarchive 的 compression-level 选项；设置失败不影响主流程。
    if (compressed && options.level >= 0 && options.level <= 9) {
        const QByteArray levelOption =
            QStringLiteral("compression-level=%1").arg(options.level).toUtf8();
        archive_write_set_options(handle, levelOption.constData());
    }
    // 密码加密：libarchive 仅对 zip 写入可靠支持（ZipCrypto）。
    if (format == QStringLiteral("zip") && !options.password.isEmpty()) {
        const QByteArray pass = options.password.toUtf8();
        archive_write_set_passphrase(handle, pass.constData());
    }
    const QByteArray encodedArchive = QFile::encodeName(archivePath);
    if (archive_write_open_filename(handle, encodedArchive.constData()) != ARCHIVE_OK) {
        if (error) {
            *error = QStringLiteral("无法创建压缩包 %1：%2")
                         .arg(archivePath, QString::fromUtf8(archive_error_string(handle)));
        }
        archive_write_free(handle);
        return false;
    }

    auto fail = [&](const QString &message) {
        if (error) {
            *error = message;
        }
        archive_write_close(handle);
        archive_write_free(handle);
        QFile::remove(archivePath);
        return false;
    };

    qint64 doneBytes = 0;
    for (const PlannedEntry &entry : entries) {
        if (cancelled && cancelled()) {
            return fail(QStringLiteral("已取消"));
        }
        struct archive_entry *item = archive_entry_new();
        if (!item) {
            return fail(QStringLiteral("内存不足"));
        }
        const QByteArray name = entry.archiveName.toUtf8();
        archive_entry_set_pathname(item, name.constData());
        archive_entry_set_filetype(item, entry.isDir ? AE_IFDIR : AE_IFREG);
        archive_entry_set_perm(item, entry.mode != 0 ? entry.mode : (entry.isDir ? 0755 : 0644));
        archive_entry_set_mtime(item, entry.mtime, 0);
        archive_entry_set_size(item, entry.isDir ? 0 : static_cast<la_int64_t>(entry.size));
        const int headerStatus = archive_write_header(handle, item);
        archive_entry_free(item);
        if (headerStatus != ARCHIVE_OK) {
            return fail(QStringLiteral("写入 %1 失败：%2")
                            .arg(entry.archiveName, QString::fromUtf8(archive_error_string(handle))));
        }
        if (entry.isDir) {
            continue;
        }
        QFile file(entry.diskPath);
        if (!file.open(QIODevice::ReadOnly)) {
            return fail(QStringLiteral("无法读取 %1：%2").arg(entry.diskPath, file.errorString()));
        }
        while (!file.atEnd()) {
            if (cancelled && cancelled()) {
                file.close();
                return fail(QStringLiteral("已取消"));
            }
            const QByteArray chunk = file.read(1 << 16);
            if (chunk.isEmpty() && file.error() != QFileDevice::NoError) {
                file.close();
                return fail(QStringLiteral("读取 %1 失败：%2")
                                .arg(entry.diskPath, file.errorString()));
            }
            if (chunk.isEmpty()) {
                break;
            }
            const la_ssize_t written = archive_write_data(handle, chunk.constData(),
                                                          static_cast<size_t>(chunk.size()));
            if (written < 0) {
                file.close();
                return fail(QStringLiteral("写入 %1 失败：%2")
                                .arg(entry.archiveName,
                                     QString::fromUtf8(archive_error_string(handle))));
            }
            doneBytes += static_cast<qint64>(written);
            if (progress) {
                progress(doneBytes, totalBytes, entry.archiveName);
            }
        }
        file.close();
    }
    if (archive_write_close(handle) != ARCHIVE_OK) {
        const QString message = QStringLiteral("完成压缩包失败：%1")
                                    .arg(QString::fromUtf8(archive_error_string(handle)));
        archive_write_free(handle);
        QFile::remove(archivePath);
        if (error) {
            *error = message;
        }
        return false;
    }
    archive_write_free(handle);
    return true;
}

} // namespace services
} // namespace miaolan
