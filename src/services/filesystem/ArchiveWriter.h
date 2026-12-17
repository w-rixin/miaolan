#pragma once

#include <QList>
#include <QString>
#include <QStringList>

#include <functional>

namespace miaolan {
namespace services {

// 压缩包写入选项：format 为 "zip"/"7z"/"tar.gz"/"tar"；
// level 为 0-9（压缩级别，-1 表示库默认）；password 仅对 zip 生效（ZipCrypto）。
struct CompressOptions {
    QString format = QStringLiteral("zip");
    int level = -1;
    QString password;
};

// 压缩包写入（libarchive）：把选中的文件/文件夹打包为 zip / 7z / tar.gz / tar。
class ArchiveWriter
{
public:
    // format: "zip"、"7z"、"tar.gz"、"tar"；其他返回 false。
    static bool isSupportedFormat(const QString &format);

    // 将 sources 打包到 archivePath（覆盖写入；失败时删除半成品）。
    // 归档内保留每个源项目的 basename；目录递归包含子项（跳过符号链接）。
    static bool compress(const QStringList &sources, const QString &archivePath,
                         const QString &format,
                         const std::function<void(qint64, qint64, const QString &)> &progress,
                         const std::function<bool()> &cancelled, QString *error);

    // 带选项的压缩：支持 7z 格式、压缩级别与 zip 密码。
    static bool compress(const QStringList &sources, const QString &archivePath,
                         const CompressOptions &options,
                         const std::function<void(qint64, qint64, const QString &)> &progress,
                         const std::function<bool()> &cancelled, QString *error);
};

} // namespace services
} // namespace miaolan
