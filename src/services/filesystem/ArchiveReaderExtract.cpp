#include "services/filesystem/ArchiveReader.h"

#include "infra/PathUtils.h"
#include "services/filesystem/ArchiveReaderSupport.h"

#include <QDir>
#include <QFile>
#include <QList>
#include <QString>

#include <archive.h>
#include <archive_entry.h>
#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

namespace miaolan {
namespace services {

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
    archive_detail::ArchiveHandle holder;
    if (!holder.handle) {
        if (error) {
            *error = QStringLiteral("无法初始化压缩包读取器");
        }
        return false;
    }
    if (!archive_detail::openArchive(holder.handle, archivePath, error)) {
        return false;
    }
    struct archive_entry *entry = nullptr;
    qint64 doneBytes = 0;
    int status = ARCHIVE_OK;
    while ((status = archive_read_next_header(holder.handle, &entry)) == ARCHIVE_OK
           || status == ARCHIVE_WARN) {
        if (cancelled && cancelled()) {
            archive_read_close(holder.handle);
            if (error) {
                *error = QStringLiteral("已取消");
            }
            return false;
        }
        const QString path = archive_detail::entryPathOf(entry);
        if (path.isEmpty()) {
            archive_read_data_skip(holder.handle);
            continue;
        }
        if (archive_detail::isUnsafePath(path)) {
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
