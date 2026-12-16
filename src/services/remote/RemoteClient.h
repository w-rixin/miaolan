#pragma once

#include "domain/RemoteModels.h"

#include <QByteArray>
#include <QString>
#include <QVector>

#include <functional>

namespace miaolan {
namespace services {

// 基于 libcurl 的远程目录访问：FTP / FTPS（显式 TLS）/ SFTP（SSH）。
// 全部为同步调用，界面层应经 commands::RemoteController 在后台线程执行。
using RemoteProgressFn = std::function<void(qint64 done, qint64 total)>;

class RemoteClient
{
public:
    static bool list(const domain::RemoteConnection &connection, const QString &remotePath,
                     const QString &password, QVector<domain::RemoteEntry> *out,
                     QString *error = nullptr);
    // resume 为 true 时基于 .part 临时文件断点续传：失败保留 .part 供下次继续，
    // 续传失败会自动清除临时文件并从头重试一次。
    static bool download(const domain::RemoteConnection &connection, const QString &remotePath,
                         const QString &localFilePath, const QString &password,
                         QString *error = nullptr, bool resume = false,
                         const RemoteProgressFn &progress = RemoteProgressFn());
    static bool upload(const domain::RemoteConnection &connection, const QString &localFilePath,
                       const QString &remotePath, const QString &password,
                       QString *error = nullptr, bool resume = false,
                       const RemoteProgressFn &progress = RemoteProgressFn());
    static bool makeDirectory(const domain::RemoteConnection &connection,
                              const QString &remotePath, const QString &password,
                              QString *error = nullptr);
    static bool renameEntry(const domain::RemoteConnection &connection, const QString &fromPath,
                            const QString &toPath, const QString &password,
                            QString *error = nullptr);
    // 删除单个文件或空目录（目录非空时由服务器拒绝）。
    static bool removeEntry(const domain::RemoteConnection &connection,
                            const QString &remotePath, bool isDirectory, const QString &password,
                            QString *error = nullptr);

    // 解析目录列表输出（支持 MLSD 事实行、Unix ls -l、DOS 风格），按 encoding 解码，忽略 . 与 ..。
    static QVector<domain::RemoteEntry> parseListing(const QByteArray &data,
                                                     const QString &encoding);
};

} // namespace services
} // namespace miaolan
