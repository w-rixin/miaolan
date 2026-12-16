#pragma once

#include "domain/RemoteModels.h"

#include <QByteArray>
#include <QString>
#include <QVector>

namespace miaolan {
namespace services {

// WebDAV（HTTP / HTTPS）：目录列表（PROPFIND Depth:1）、新建目录（MKCOL）、
// 重命名/移动（MOVE）、删除（DELETE）。上传下载复用 RemoteClient 的 PUT / GET。
namespace RemoteDav {

bool list(const domain::RemoteConnection &connection, const QString &remotePath,
          const QString &password, QVector<domain::RemoteEntry> *out, QString *error = nullptr);
bool makeDirectory(const domain::RemoteConnection &connection, const QString &remotePath,
                   const QString &password, QString *error = nullptr);
bool move(const domain::RemoteConnection &connection, const QString &fromPath,
          const QString &toPath, const QString &password, QString *error = nullptr);
bool remove(const domain::RemoteConnection &connection, const QString &remotePath,
            const QString &password, QString *error = nullptr);

// 解析 PROPFIND 207 Multi-Status 响应；跳过请求目录自身，返回其直接子项。
QVector<domain::RemoteEntry> parseMultistatus(const QByteArray &xml, const QString &requestPath);

} // namespace RemoteDav

} // namespace services
} // namespace miaolan
