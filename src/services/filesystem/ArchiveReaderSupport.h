#pragma once

#include <QString>

struct archive;
struct archive_entry;

namespace miaolan {
namespace services {
namespace archive_detail {

// 压缩包读取公共支撑（ArchiveReader 内部使用）：libarchive RAII 句柄、路径规范与打开逻辑。
struct ArchiveHandle {
    struct archive *handle = nullptr;
    ArchiveHandle();
    ~ArchiveHandle();
    ArchiveHandle(const ArchiveHandle &) = delete;
    ArchiveHandle &operator=(const ArchiveHandle &) = delete;
};

QString normalizeEntryPath(const QString &raw);
bool isUnsafePath(const QString &path);
bool openArchive(struct archive *handle, const QString &archivePath, QString *error);
QString entryPathOf(struct archive_entry *entry);

} // namespace archive_detail
} // namespace services
} // namespace miaolan
