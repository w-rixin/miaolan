#include "domain/RemoteModels.h"

#include <QJsonValue>
#include <QStringList>

namespace miaolan {
namespace domain {
namespace {

constexpr int kMaxNameLength = 64;
constexpr int kMaxHostLength = 255;
constexpr int kMaxUserLength = 128;
constexpr int kMaxEncodingLength = 32;

bool fail(QString *error, const QString &message)
{
    if (error) {
        *error = message;
    }
    return false;
}

bool hasControlChar(const QString &text)
{
    for (const QChar ch : text) {
        const ushort code = ch.unicode();
        if (code < 0x20 || code == 0x7f) {
            return true;
        }
    }
    return false;
}

bool hasWhitespace(const QString &text)
{
    for (const QChar ch : text) {
        if (ch.isSpace()) {
            return true;
        }
    }
    return false;
}

bool isHostChar(const QChar ch)
{
    const ushort code = ch.unicode();
    if ((code >= 'a' && code <= 'z') || (code >= 'A' && code <= 'Z')
        || (code >= '0' && code <= '9')) {
        return true;
    }
    return ch == QLatin1Char('.') || ch == QLatin1Char('-') || ch == QLatin1Char('_')
           || ch == QLatin1Char(':');
}

bool normalizeEncoding(const QString &raw, QString *out)
{
    const QString text = raw.trimmed();
    if (text.isEmpty()) {
        *out = QStringLiteral("UTF-8");
        return true;
    }
    if (text.size() > kMaxEncodingLength) {
        return false;
    }
    const QString lower = text.toLower();
    if (lower == QLatin1String("utf-8") || lower == QLatin1String("utf8")) {
        *out = QStringLiteral("UTF-8");
        return true;
    }
    if (lower == QLatin1String("gbk") || lower == QLatin1String("gb2312")
        || lower == QLatin1String("gb18030")) {
        *out = QStringLiteral("GB18030");
        return true;
    }
    return false;
}

bool readStringField(const QJsonObject &object, const QString &key, QString *out, QString *error)
{
    const QJsonValue value = object.value(key);
    if (value.isUndefined() || value.isNull()) {
        out->clear();
        return true;
    }
    if (!value.isString()) {
        return fail(error, QStringLiteral("远程连接字段类型错误：%1").arg(key));
    }
    *out = value.toString();
    return true;
}

} // namespace

QString remoteProtocolTitle(RemoteProtocol protocol)
{
    switch (protocol) {
    case RemoteProtocol::Ftps:
        return QStringLiteral("FTPS");
    case RemoteProtocol::Sftp:
        return QStringLiteral("SFTP");
    case RemoteProtocol::WebDav:
        return QStringLiteral("WebDAV");
    case RemoteProtocol::WebDavs:
        return QStringLiteral("WebDAV (HTTPS)");
    case RemoteProtocol::Ftp:
    default:
        return QStringLiteral("FTP");
    }
}

QString remoteProtocolKey(RemoteProtocol protocol)
{
    switch (protocol) {
    case RemoteProtocol::Ftps:
        return QStringLiteral("ftps");
    case RemoteProtocol::Sftp:
        return QStringLiteral("sftp");
    case RemoteProtocol::WebDav:
        return QStringLiteral("webdav");
    case RemoteProtocol::WebDavs:
        return QStringLiteral("webdavs");
    case RemoteProtocol::Ftp:
    default:
        return QStringLiteral("ftp");
    }
}

bool remoteProtocolFromKey(const QString &key, RemoteProtocol *protocol)
{
    if (!protocol) {
        return false;
    }
    const QString lower = key.trimmed().toLower();
    if (lower == QLatin1String("ftp")) {
        *protocol = RemoteProtocol::Ftp;
        return true;
    }
    if (lower == QLatin1String("ftps")) {
        *protocol = RemoteProtocol::Ftps;
        return true;
    }
    if (lower == QLatin1String("sftp")) {
        *protocol = RemoteProtocol::Sftp;
        return true;
    }
    if (lower == QLatin1String("webdav") || lower == QLatin1String("dav")) {
        *protocol = RemoteProtocol::WebDav;
        return true;
    }
    if (lower == QLatin1String("webdavs") || lower == QLatin1String("davs")) {
        *protocol = RemoteProtocol::WebDavs;
        return true;
    }
    return false;
}

int defaultRemotePort(RemoteProtocol protocol)
{
    switch (protocol) {
    case RemoteProtocol::Sftp:
        return 22;
    case RemoteProtocol::WebDav:
        return 80;
    case RemoteProtocol::WebDavs:
        return 443;
    default:
        return 21;
    }
}

bool isWebDavProtocol(RemoteProtocol protocol)
{
    return protocol == RemoteProtocol::WebDav || protocol == RemoteProtocol::WebDavs;
}

bool normalizeRemoteConnection(const RemoteConnection &raw, RemoteConnection *normalized,
                               QString *error)
{
    if (!normalized) {
        return fail(error, QStringLiteral("远程连接输出参数为空"));
    }
    RemoteConnection out;
    out.id = raw.id.trimmed();
    if (out.id.size() > kMaxNameLength || hasControlChar(out.id)) {
        return fail(error, QStringLiteral("连接标识无效"));
    }
    out.name = raw.name.trimmed();
    if (out.name.isEmpty() || out.name.size() > kMaxNameLength || hasControlChar(out.name)) {
        return fail(error, QStringLiteral("连接名称不能为空、不超过 %1 个字符且不含控制字符")
                               .arg(kMaxNameLength));
    }

    out.protocol = raw.protocol;
    QString host = raw.host.trimmed();
    const QString lower = host.toLower();
    struct SchemeProtocol {
        const char *scheme;
        RemoteProtocol protocol;
    };
    const SchemeProtocol schemes[] = {
        {"webdavs://", RemoteProtocol::WebDavs}, {"webdav://", RemoteProtocol::WebDav},
        {"https://", RemoteProtocol::WebDavs},   {"http://", RemoteProtocol::WebDav},
        {"ftps://", RemoteProtocol::Ftps},       {"sftp://", RemoteProtocol::Sftp},
        {"ftp://", RemoteProtocol::Ftp},
    };
    for (const SchemeProtocol &item : schemes) {
        const QString scheme = QString::fromLatin1(item.scheme);
        if (lower.startsWith(scheme)) {
            out.protocol = item.protocol;
            host = host.mid(scheme.size());
            break;
        }
    }
    const int slash = host.indexOf(QLatin1Char('/'));
    if (slash >= 0) {
        host = host.left(slash);
    }
    if (host.isEmpty()) {
        return fail(error, QStringLiteral("主机地址不能为空"));
    }
    if (hasControlChar(host) || hasWhitespace(host) || host.contains(QLatin1Char('@'))
        || host.contains(QLatin1Char('\\'))) {
        return fail(error, QStringLiteral("主机地址无效：%1").arg(raw.host));
    }

    int port = raw.port;
    if (host.startsWith(QLatin1Char('['))) {
        const int close = host.indexOf(QLatin1Char(']'));
        if (close < 0) {
            return fail(error, QStringLiteral("主机地址无效：%1").arg(raw.host));
        }
        const QString rest = host.mid(close + 1);
        host = host.mid(1, close - 1);
        if (!rest.isEmpty()) {
            if (!rest.startsWith(QLatin1Char(':'))) {
                return fail(error, QStringLiteral("主机地址无效：%1").arg(raw.host));
            }
            bool ok = false;
            const int parsed = rest.mid(1).toInt(&ok);
            if (!ok) {
                return fail(error, QStringLiteral("端口无效：%1").arg(rest.mid(1)));
            }
            port = parsed;
        }
    } else if (host.count(QLatin1Char(':')) == 1) {
        const int colon = host.indexOf(QLatin1Char(':'));
        const QString portText = host.mid(colon + 1);
        bool ok = false;
        const int parsed = portText.toInt(&ok);
        if (!ok) {
            return fail(error, QStringLiteral("端口无效：%1").arg(portText));
        }
        port = parsed;
        host = host.left(colon);
    }
    if (host.isEmpty() || host.size() > kMaxHostLength) {
        return fail(error, QStringLiteral("主机地址不能为空且不超过 %1 个字符").arg(kMaxHostLength));
    }
    for (const QChar ch : host) {
        if (!isHostChar(ch)) {
            return fail(error, QStringLiteral("主机地址无效：%1").arg(raw.host));
        }
    }
    if (port == 0) {
        port = defaultRemotePort(out.protocol);
    }
    if (port < 1 || port > 65535) {
        return fail(error, QStringLiteral("端口必须在 1–65535 之间"));
    }
    out.host = host;
    out.port = port;

    out.username = raw.username.trimmed();
    if (out.username.size() > kMaxUserLength || hasControlChar(out.username)) {
        return fail(error, QStringLiteral("用户名不能超过 %1 个字符且不含控制字符")
                               .arg(kMaxUserLength));
    }
    if (!normalizeRemotePath(raw.remotePath, &out.remotePath, error)) {
        return false;
    }
    if (!normalizeEncoding(raw.encoding, &out.encoding)) {
        return fail(error, QStringLiteral("不支持的远程列表编码：%1（可选 UTF-8 或 GB18030）")
                               .arg(raw.encoding.trimmed()));
    }
    *normalized = out;
    if (error) {
        error->clear();
    }
    return true;
}

QJsonObject remoteConnectionToJson(const RemoteConnection &connection)
{
    QJsonObject object;
    object.insert(QStringLiteral("id"), connection.id);
    object.insert(QStringLiteral("name"), connection.name);
    object.insert(QStringLiteral("protocol"), remoteProtocolKey(connection.protocol));
    object.insert(QStringLiteral("host"), connection.host);
    object.insert(QStringLiteral("port"), connection.port);
    object.insert(QStringLiteral("username"), connection.username);
    object.insert(QStringLiteral("remotePath"), connection.remotePath);
    object.insert(QStringLiteral("encoding"), connection.encoding);
    return object;
}

bool remoteConnectionFromJson(const QJsonObject &object, RemoteConnection *connection,
                              QString *error)
{
    if (!connection) {
        return fail(error, QStringLiteral("远程连接输出参数为空"));
    }
    RemoteConnection raw;
    QString protocolKey;
    if (!readStringField(object, QStringLiteral("id"), &raw.id, error)
        || !readStringField(object, QStringLiteral("name"), &raw.name, error)
        || !readStringField(object, QStringLiteral("protocol"), &protocolKey, error)
        || !readStringField(object, QStringLiteral("host"), &raw.host, error)
        || !readStringField(object, QStringLiteral("username"), &raw.username, error)
        || !readStringField(object, QStringLiteral("remotePath"), &raw.remotePath, error)
        || !readStringField(object, QStringLiteral("encoding"), &raw.encoding, error)) {
        return false;
    }
    if (protocolKey.isEmpty()) {
        raw.protocol = RemoteProtocol::Ftp;
    } else if (!remoteProtocolFromKey(protocolKey, &raw.protocol)) {
        return fail(error, QStringLiteral("未知的远程协议：%1").arg(protocolKey));
    }
    const QJsonValue portValue = object.value(QStringLiteral("port"));
    if (portValue.isUndefined() || portValue.isNull()) {
        raw.port = 0;
    } else if (!portValue.isDouble()) {
        return fail(error, QStringLiteral("远程连接字段类型错误：port"));
    } else {
        const double number = portValue.toDouble();
        if (number < 0 || number > 65535 || number != static_cast<double>(static_cast<int>(number))) {
            return fail(error, QStringLiteral("端口必须在 1–65535 之间"));
        }
        raw.port = static_cast<int>(number);
    }
    return normalizeRemoteConnection(raw, connection, error);
}

} // namespace domain
} // namespace miaolan
