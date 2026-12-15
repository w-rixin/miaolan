#include "services/filesystem/ArchiveReaderSupport.h"

#include "infra/TextCodec.h"
#include "services/filesystem/ArchiveReader.h"

#include <QByteArray>
#include <QFile>
#include <QStringList>

#include <archive.h>
#include <archive_entry.h>

namespace miaolan {
namespace services {
namespace archive_detail {
namespace {

void configureCharset(struct archive *handle)
{
    // libarchive 把非 UTF-8 标志的 zip 文件名按 hdrcharset 源字符集转换为当前 locale 字符集。
    static const char *const kOptions[] = {"zip:hdrcharset=CP936", "zip:hdrcharset=GBK",
                                           "zip:hdrcharset=GB18030"};
    for (const char *option : kOptions) {
        if (archive_read_set_options(handle, option) == ARCHIVE_OK) {
            return;
        }
    }
}

} // namespace

ArchiveHandle::ArchiveHandle() : handle(archive_read_new())
{
}

ArchiveHandle::~ArchiveHandle()
{
    if (handle) {
        archive_read_free(handle);
    }
}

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
    ArchiveReader::ensureUtf8Locale();
    archive_read_support_filter_all(handle);
    archive_read_support_format_all(handle);
    configureCharset(handle);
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

} // namespace archive_detail
} // namespace services
} // namespace miaolan
