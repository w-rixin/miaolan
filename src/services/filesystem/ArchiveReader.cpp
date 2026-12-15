#include "services/filesystem/ArchiveReader.h"

#include "services/filesystem/ArchiveReaderSupport.h"

#include <QSet>
#include <QStringList>

#include <archive.h>
#include <archive_entry.h>
#include <clocale>
#include <langinfo.h>
#include <mutex>
#include <strings.h>

namespace miaolan {
namespace services {
namespace {

bool isUtf8Codeset(const char *codeset)
{
    if (!codeset) {
        return false;
    }
    return ::strcasecmp(codeset, "UTF-8") == 0 || ::strcasecmp(codeset, "UTF8") == 0;
}

} // namespace

void ArchiveReader::ensureUtf8Locale()
{
    static std::once_flag once;
    std::call_once(once, []() {
        if (isUtf8Codeset(nl_langinfo(CODESET))) {
            return;
        }
        static const char *const kLocales[] = {"C.UTF-8", "C.utf8", "en_US.UTF-8",
                                               "zh_CN.UTF-8"};
        for (const char *name : kLocales) {
            if (std::setlocale(LC_CTYPE, name) != nullptr
                && isUtf8Codeset(nl_langinfo(CODESET))) {
                return;
            }
        }
    });
}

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
    int status = ARCHIVE_OK;
    while ((status = archive_read_next_header(holder.handle, &entry)) == ARCHIVE_OK
           || status == ARCHIVE_WARN) {
        const QString path = archive_detail::entryPathOf(entry);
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
    const QString wanted = archive_detail::normalizeEntryPath(entryPath);
    struct archive_entry *entry = nullptr;
    int status = ARCHIVE_OK;
    while ((status = archive_read_next_header(holder.handle, &entry)) == ARCHIVE_OK
           || status == ARCHIVE_WARN) {
        const QString path = archive_detail::entryPathOf(entry);
        if (!path.isEmpty() && path == wanted) {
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

} // namespace services
} // namespace miaolan
