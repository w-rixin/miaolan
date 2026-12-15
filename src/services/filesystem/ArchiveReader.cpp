#include "services/filesystem/ArchiveReader.h"

#include "infra/PathUtils.h"
#include "infra/TextCodec.h"

#include <QDir>
#include <QFile>
#include <QSet>
#include <QStringList>

#include <archive.h>
#include <archive_entry.h>
#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

namespace miaolan {
namespace services {
namespace {

struct ArchiveHandle {
    struct archive *handle = nullptr;
    ArchiveHandle() : handle(archive_read_new()) {}
    ~ArchiveHandle()
    {
        if (handle) {
            archive_read_free(handle);
        }
    }
    ArchiveHandle(const ArchiveHandle &) = delete;
    ArchiveHandle &operator=(const ArchiveHandle &) = delete;
};

QString normalizeEntryPath(const QString &raw)
{
    QString value = raw;
    value.replace(QLatin1Char('\\'), QLatin1Char('/'));
    while (value.startsWith(QStringLiteral("./"))) {
        value.remove(0, 2);
    }
    while (value.startsWith(QLatin1Char('/'))) {
        value.remove(0, 1);
    }
    while (value.endsWith(QLatin1Char('/')) && value.size() > 1) {
        value.chop(1);
    }
    return value;
}

bool isUnsafePath(const QString &path)
{
    if (path.isEmpty()) {
        return true;
    }
    const QStringList parts = path.split(QLatin1Char('/'));
    for (const QString &part : parts) {
        if (part == QStringLiteral("..") || part == QStringLiteral(".")) {
            return true;
        }
    }
    return false;
}

bool openArchive(struct archive *handle, const QString &archivePath, QString *error)
{
    archive_read_support_filter_all(handle);
    archive_read_support_format_all(handle);
    // 无 UTF-8 标志的 zip 文件名按 GBK/GB18030 转码（国产环境常见）；带标志的条目不受影响。
    const int optionStatus = archive_read_set_options(handle, "zip:hdrcharset=CP936");
    Q_UNUSED(optionStatus);
    const QByteArray encoded = QFile::encodeName(archivePath);
    if (archive_read_open_filename(handle, encoded.constData(), 65536) != ARCHIVE_OK) {
        if (error) {
            *error = QStringLiteral("无法打开压缩包：%1")
                         .arg(QString::fromUtf8(archive_error_string(handle)));
        }
        return false;
    }
    return true;
}

QString entryPathOf(struct archive_entry *entry)
{
    const char *raw = archive_entry_pathname(entry);
    if (!raw) {
        return QString();
    }
    return normalizeEntryPath(infra::decodeLegacyName(QByteArray(raw)));
}

} // namespace

bool ArchiveReader::isArchiveFileName(const QString &name)
{
    static const QSet<QString> kSuffixes = {
        QStringLiteral("zip"), QStringLiteral("7z"),  QStringLiteral("rar"),
        QStringLiteral("tar"), QStringLiteral("gz"),  QStringLiteral("bz2"),
        QStringLiteral("xz"),  QStringLiteral("tgz"), QStringLiteral("tbz2"),
        QStringLiteral("txz"), QStringLiteral("iso")};
    const int dot = name.lastIndexOf(QLatin1Char('.'));
    if (dot <= 0 || dot == name.size() - 1) {
        return false;
    }
    return kSuffixes.contains(name.mid(dot + 1).toLower());
}

bool ArchiveReader::list(const QString &archivePath, QList<ArchiveEntryInfo> *entries,
                         QString *error)
{
    if (entries) {
        entries->clear();
    }
    ArchiveHandle holder;
    if (!holder.handle) {
        if (error) {
            *error = QStringLiteral("无法初始化压缩包读取器");
        }
        return false;
    }
    if (!openArchive(holder.handle, archivePath, error)) {
        return false;
    }
    struct archive_entry *entry = nullptr;
    int status = ARCHIVE_OK;
    while ((status = archive_read_next_header(holder.handle, &entry)) == ARCHIVE_OK
           || status == ARCHIVE_WARN) {
        if (status == ARCHIVE_WARN) {
            archive_read_data_skip(holder.handle);
            continue;
        }
        const QString path = entryPathOf(entry);
        if (!path.isEmpty()) {
            ArchiveEntryInfo info;
            info.path = path;
            info.isDir = archive_entry_filetype(entry) == AE_IFDIR;
            info.size = archive_entry_size_is_set(entry) ? archive_entry_size(entry) : 0;
            info.modifiedSecs = static_cast<qint64>(archive_entry_mtime(entry));
            if (entries) {
                entries->append(info);
            }
        }
        archive_read_data_skip(holder.handle);
    }
    archive_read_close(holder.handle);
    if (status != ARCHIVE_EOF) {
        if (error) {
            *error = QStringLiteral("读取压缩包失败：%1")
                         .arg(QString::fromUtf8(archive_error_string(holder.handle)));
        }
        return false;
    }
    return true;
}

bool ArchiveReader::readEntry(const QString &archivePath, const QString &entryPath,
                              qint64 maxBytes, QByteArray *data, QString *error)
{
    if (data) {
        data->clear();
    }
    ArchiveHandle holder;
    if (!holder.handle) {
        if (error) {
            *error = QStringLiteral("无法初始化压缩包读取器");
        }
        return false;
    }
    if (!openArchive(holder.handle, archivePath, error)) {
        return false;
    }
    const QString wanted = normalizeEntryPath(entryPath);
    struct archive_entry *entry = nullptr;
    int status = ARCHIVE_OK;
    while ((status = archive_read_next_header(holder.handle, &entry)) == ARCHIVE_OK
           || status == ARCHIVE_WARN) {
        const QString path = entryPathOf(entry);
        if (status == ARCHIVE_OK && path == wanted) {
            QByteArray result;
            char buffer[65536];
            const qint64 limit = maxBytes > 0 ? maxBytes : -1;
            while (true) {
                const la_ssize_t bytesRead =
                    archive_read_data(holder.handle, buffer, sizeof(buffer));
                if (bytesRead < 0) {
                    if (error) {
                        *error = QStringLiteral("读取压缩包条目失败：%1")
                                     .arg(QString::fromUtf8(archive_error_string(holder.handle)));
                    }
                    archive_read_close(holder.handle);
                    return false;
                }
                if (bytesRead == 0) {
                    break;
                }
                qint64 take = bytesRead;
                if (limit >= 0 && result.size() + take > limit) {
                    take = limit - result.size();
                }
                if (take > 0) {
                    result.append(buffer, static_cast<int>(take));
                }
                if (limit >= 0 && result.size() >= limit) {
                    break;
                }
            }
            archive_read_close(holder.handle);
            if (data) {
                *data = result;
            }
            return true;
        }
        archive_read_data_skip(holder.handle);
    }
    archive_read_close(holder.handle);
    if (error) {
        *error = QStringLiteral("压缩包内未找到条目：%1").arg(wanted);
    }
    return false;
}

bool ArchiveReader::extractAll(const QString &archivePath, const QString &destDir,
                               const std::function<bool()> &cancelled,
                               const std::function<void(qint64, qint64, const QString &)> &progress,
                               QString *error)
{
    QList<ArchiveEntryInfo> entries;
    if (!list(archivePath, &entries, error)) {
        return false;
    }
    qint64 totalBytes = 0;
    for (const ArchiveEntryInfo &info : entries) {
        if (!info.isDir) {
            totalBytes += info.size;
        }
    }
    if (!QDir().mkpath(destDir)) {
        if (error) {
            *error = QStringLiteral("无法创建目标目录：%1").arg(destDir);
        }
        return false;
    }
    ArchiveHandle holder;
    if (!holder.handle) {
        if (error) {
            *error = QStringLiteral("无法初始化压缩包读取器");
        }
        return false;
    }
    if (!openArchive(holder.handle, archivePath, error)) {
        return false;
    }
    struct archive_entry *entry = nullptr;
    qint64 doneBytes = 0;
    int status = ARCHIVE_OK;
    while ((status = archive_read_next_header(holder.handle, &entry)) == ARCHIVE_OK
           || status == ARCHIVE_WARN) {
        if (status == ARCHIVE_WARN) {
            archive_read_data_skip(holder.handle);
            continue;
        }
        if (cancelled && cancelled()) {
            archive_read_close(holder.handle);
            if (error) {
                *error = QStringLiteral("已取消");
            }
            return false;
        }
        const QString path = entryPathOf(entry);
        if (path.isEmpty()) {
            archive_read_data_skip(holder.handle);
            continue;
        }
        if (isUnsafePath(path)) {
            archive_read_close(holder.handle);
            if (error) {
                *error = QStringLiteral("压缩包包含非法路径：%1").arg(path);
            }
            return false;
        }
        const QString target = path::child(destDir, path);
        const bool isDir = archive_entry_filetype(entry) == AE_IFDIR;
        if (isDir) {
            QDir().mkpath(target);
            archive_read_data_skip(holder.handle);
            continue;
        }
        if (archive_entry_filetype(entry) != AE_IFREG) {
            archive_read_data_skip(holder.handle);
            continue; // 符号链接/设备等不落盘
        }
        const int slash = target.lastIndexOf(QLatin1Char('/'));
        if (slash > 0) {
            QDir().mkpath(target.left(slash));
        }
        const QByteArray encoded = QFile::encodeName(target);
        const int fd = ::open(encoded.constData(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);
        if (fd < 0) {
            archive_read_close(holder.handle);
            if (error) {
                *error = QStringLiteral("无法写入 %1：%2")
                             .arg(target, QString::fromLocal8Bit(std::strerror(errno)));
            }
            return false;
        }
        bool ok = true;
        char buffer[65536];
        while (true) {
            if (cancelled && cancelled()) {
                ok = false;
                if (error) {
                    *error = QStringLiteral("已取消");
                }
                break;
            }
            const la_ssize_t bytesRead =
                archive_read_data(holder.handle, buffer, sizeof(buffer));
            if (bytesRead < 0) {
                ok = false;
                if (error) {
                    *error = QStringLiteral("解压 %1 失败：%2")
                                 .arg(target,
                                      QString::fromUtf8(archive_error_string(holder.handle)));
                }
                break;
            }
            if (bytesRead == 0) {
                break;
            }
            qint64 written = 0;
            while (written < bytesRead) {
                const ssize_t count =
                    ::write(fd, buffer + written, static_cast<size_t>(bytesRead - written));
                if (count <= 0) {
                    ok = false;
                    if (error) {
                        *error = QStringLiteral("写入 %1 失败：%2")
                                     .arg(target,
                                          QString::fromLocal8Bit(std::strerror(errno)));
                    }
                    break;
                }
                written += count;
            }
            if (!ok) {
                break;
            }
            doneBytes += bytesRead;
            if (progress) {
                progress(doneBytes, totalBytes, path);
            }
        }
        ::close(fd);
        if (!ok) {
            ::unlink(encoded.constData());
            archive_read_close(holder.handle);
            return false;
        }
        const mode_t mode = static_cast<mode_t>(archive_entry_perm(entry) & 0777);
        ::chmod(encoded.constData(), mode == 0 ? 0644 : mode);
        const time_t mtime = static_cast<time_t>(archive_entry_mtime(entry));
        if (archive_entry_mtime_is_set(entry)) {
            struct timespec timePoints[2];
            timePoints[0].tv_sec = mtime;
            timePoints[0].tv_nsec = 0;
            timePoints[1].tv_sec = mtime;
            timePoints[1].tv_nsec = 0;
            ::utimensat(AT_FDCWD, encoded.constData(), timePoints, 0);
        }
        if (progress) {
            progress(doneBytes, totalBytes, path);
        }
    }
    archive_read_close(holder.handle);
    if (status != ARCHIVE_EOF) {
        if (error) {
            *error = QStringLiteral("读取压缩包失败：%1")
                         .arg(QString::fromUtf8(archive_error_string(holder.handle)));
        }
        return false;
    }
    return true;
}

} // namespace services
} // namespace miaolan
