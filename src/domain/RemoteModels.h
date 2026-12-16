#pragma once

#include <QJsonObject>
#include <QMetaType>
#include <QString>
#include <QVector>
#include <QtGlobal>

namespace miaolan {
namespace domain {

// 远程协议：FTP（明文）、FTPS（显式 TLS）、SFTP（SSH）、WebDAV（HTTP/HTTPS）。
enum class RemoteProtocol { Ftp = 0, Ftps = 1, Sftp = 2, WebDav = 3, WebDavs = 4 };

// 一条远程连接配置（密码不落配置，另行加密保存）。
struct RemoteConnection {
    QString id;
    QString name;
    RemoteProtocol protocol = RemoteProtocol::Ftp;
    QString host;
    int port = 0; // 0 表示使用协议默认端口
    QString username;
    QString remotePath = QStringLiteral("/");
    QString encoding = QStringLiteral("UTF-8");
};

struct RemoteEntry {
    QString name;
    bool isDir = false;
    qint64 size = 0;
    qint64 mtime = 0;
};

QString remoteProtocolTitle(RemoteProtocol protocol);
QString remoteProtocolKey(RemoteProtocol protocol);
bool remoteProtocolFromKey(const QString &key, RemoteProtocol *protocol);
int defaultRemotePort(RemoteProtocol protocol);
bool isWebDavProtocol(RemoteProtocol protocol);

// 规范化并校验连接配置：名称必填、主机去协议前缀与端口、远程路径绝对化、编码限 UTF-8/GB18030。
bool normalizeRemoteConnection(const RemoteConnection &raw, RemoteConnection *normalized,
                               QString *error = nullptr);

// 规范化远程目录路径（以 / 开头、去重复斜杠与尾部斜杠、禁止 . 与 .. 段）。
bool normalizeRemotePath(const QString &raw, QString *normalized, QString *error = nullptr);

// 生成可直接交给 libcurl 的远程地址（默认端口省略、路径按百分号编码）。
QString makeRemoteUrl(const RemoteConnection &connection, const QString &remotePath);
QString joinRemotePath(const QString &base, const QString &name);

// 面板远程标签的伪路径：remote://<连接 ID><远程绝对路径>，例如 remote://<uuid>/home/user。
QString makeRemoteTabPath(const QString &connectionId, const QString &remotePath);
bool isRemoteTabPath(const QString &path);
// 解析伪路径；连接 ID 缺失或远程路径不合法时返回 false。
bool parseRemoteTabPath(const QString &path, QString *connectionId, QString *remotePath);
QString parentRemotePath(const QString &path);
bool isSafeRemoteName(const QString &name);

QJsonObject remoteConnectionToJson(const RemoteConnection &connection);
bool remoteConnectionFromJson(const QJsonObject &object, RemoteConnection *connection,
                              QString *error = nullptr);

} // namespace domain
} // namespace miaolan

Q_DECLARE_METATYPE(miaolan::domain::RemoteEntry)
Q_DECLARE_METATYPE(QVector<miaolan::domain::RemoteEntry>)
