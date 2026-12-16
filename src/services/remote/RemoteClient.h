#pragma once

#include "domain/RemoteModels.h"

#include <QByteArray>
#include <QString>
#include <QVector>

namespace miaolan {
namespace services {

// 基于 libcurl 的远程目录访问：FTP / FTPS（显式 TLS）/ SFTP（SSH）。
// 全部为同步调用，界面层应经 commands::RemoteController 在后台线程执行。
class RemoteClient
{
public:
    static bool list(const domain::RemoteConnection &connection, const QString &remotePath,
                     const QString &password, QVector<domain::RemoteEntry> *out,
                     QString *error = nullptr);
    static bool download(const domain::RemoteConnection &connection, const QString &remotePath,
                         const QString &localFilePath, const QString &password,
                         QString *error = nullptr);
    static bool upload(const domain::RemoteConnection &connection, const QString &localFilePath,
                       const QString &remotePath, const QString &password,
                       QString *error = nullptr);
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
