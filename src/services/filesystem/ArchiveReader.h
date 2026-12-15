#pragma once

#include <QByteArray>
#include <QList>
#include <QString>

#include <functional>

namespace miaolan {
namespace services {

struct ArchiveEntryInfo {
    QString path;
    qint64 size = 0;
    qint64 modifiedSecs = 0;
    bool isDir = false;
};

// 压缩包只读访问（libarchive）：列清单、读取单个条目、解压全部。
// 文件名解码：libarchive 按 UTF-8 返回；非 UTF-8 字节经 infra::decodeLegacyName 按 GB18030 兜底。
class ArchiveReader
{
public:
    // 确保进程字符集为 UTF-8（libarchive 文件名转换目标取当前 locale；
    // C/POSIX locale 下中文文件名会转换失败被丢弃）。进程内首次调用生效。
    static void ensureUtf8Locale();

    static bool isArchiveFileName(const QString &name);

    static bool list(const QString &archivePath, QList<ArchiveEntryInfo> *entries, QString *error);

    // 读取指定条目的内容；maxBytes > 0 时最多读取该字节数（超出部分截断）。
    static bool readEntry(const QString &archivePath, const QString &entryPath, qint64 maxBytes,
                          QByteArray *data, QString *error);

    // 解压全部条目到 destDir（拒绝路径穿越条目；跳过符号链接/设备）。
    // cancelled 返回 true 时中止并尽力清理当前写入的文件。
    static bool extractAll(const QString &archivePath, const QString &destDir,
                           const std::function<bool()> &cancelled,
                           const std::function<void(qint64, qint64, const QString &)> &progress,
                           QString *error);
};

} // namespace services
} // namespace miaolan
