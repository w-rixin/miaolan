#include "domain/RemoteModels.h"

#include <QStringList>
#include <QUrl>

namespace {

const char *const kRemoteTabScheme = "remote://";

} // namespace

namespace miaolan {
namespace domain {
namespace {

constexpr int kMaxPathLength = 4096;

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

} // namespace

bool isSafeRemoteName(const QString &name)
{
    if (name.isEmpty() || name.size() > 255 || hasControlChar(name)) {
        return false;
    }
    if (name == QLatin1String(".") || name == QLatin1String("..")) {
        return false;
    }
    return !name.contains(QLatin1Char('/')) && !name.contains(QLatin1Char('\\'));
}

bool normalizeRemotePath(const QString &raw, QString *normalized, QString *error)
{
    if (!normalized) {
        return fail(error, QStringLiteral("远程路径输出参数为空"));
    }
    QString path = raw.trimmed();
    path.replace(QLatin1Char('\\'), QLatin1Char('/'));
    if (path.isEmpty()) {
        path = QStringLiteral("/");
    }
    if (!path.startsWith(QLatin1Char('/'))) {
        path.prepend(QLatin1Char('/'));
    }
    while (path.contains(QStringLiteral("//"))) {
        path.replace(QStringLiteral("//"), QStringLiteral("/"));
    }
    if (path.size() > kMaxPathLength) {
        return fail(error, QStringLiteral("远程路径不能超过 %1 个字符").arg(kMaxPathLength));
    }
    if (hasControlChar(path)) {
        return fail(error, QStringLiteral("远程路径不能包含控制字符"));
    }
    const QStringList segments = path.split(QLatin1Char('/'), QString::SkipEmptyParts);
    for (const QString &segment : segments) {
        if (segment == QLatin1String(".") || segment == QLatin1String("..")) {
            return fail(error, QStringLiteral("远程路径不能包含 . 或 .. 段"));
        }
    }
    if (path.size() > 1 && path.endsWith(QLatin1Char('/'))) {
        path.chop(1);
    }
    *normalized = path;
    if (error) {
        error->clear();
    }
    return true;
}

QString makeRemoteUrl(const RemoteConnection &connection, const QString &remotePath)
{
    const QString host = connection.host.trimmed();
    if (host.isEmpty()) {
        return QString();
    }
    QString path;
    if (!normalizeRemotePath(remotePath, &path, nullptr)) {
        return QString();
    }
    QString scheme = QStringLiteral("ftp");
    if (connection.protocol == RemoteProtocol::Ftps) {
        scheme = QStringLiteral("ftps");
    } else if (connection.protocol == RemoteProtocol::Sftp) {
        scheme = QStringLiteral("sftp");
    } else if (connection.protocol == RemoteProtocol::WebDav) {
        scheme = QStringLiteral("http");
    } else if (connection.protocol == RemoteProtocol::WebDavs) {
        scheme = QStringLiteral("https");
    }
    QUrl url;
    url.setScheme(scheme);
    url.setHost(host);
    const int defaultPort = defaultRemotePort(connection.protocol);
    if (connection.port > 0 && connection.port != defaultPort) {
        url.setPort(connection.port);
    }
    url.setPath(path, QUrl::DecodedMode);
    if (!url.isValid() || url.host().isEmpty()) {
        return QString();
    }
    return QString::fromLatin1(url.toEncoded());
}

QString joinRemotePath(const QString &base, const QString &name)
{
    if (!isSafeRemoteName(name)) {
        return QString();
    }
    QString normalized;
    if (!normalizeRemotePath(base, &normalized, nullptr)) {
        return QString();
    }
    if (normalized == QLatin1String("/")) {
        return QLatin1Char('/') + name;
    }
    return normalized + QLatin1Char('/') + name;
}

QString makeRemoteTabPath(const QString &connectionId, const QString &remotePath)
{
    const QString id = connectionId.trimmed();
    if (id.isEmpty() || id.size() > 128 || hasControlChar(id) || id.contains(QLatin1Char('/'))
        || id.contains(QLatin1Char(':')) || id.contains(QLatin1Char('?'))
        || id.contains(QLatin1Char('#'))) {
        return QString();
    }
    QString normalized;
    if (!normalizeRemotePath(remotePath, &normalized, nullptr)) {
        return QString();
    }
    return QString::fromLatin1(kRemoteTabScheme) + id + normalized;
}

bool isRemoteTabPath(const QString &path)
{
    return path.startsWith(QLatin1String(kRemoteTabScheme));
}

bool parseRemoteTabPath(const QString &path, QString *connectionId, QString *remotePath)
{
    if (!isRemoteTabPath(path)) {
        return false;
    }
    const QString rest = path.mid(static_cast<int>(qstrlen(kRemoteTabScheme)));
    const int slash = rest.indexOf(QLatin1Char('/'));
    const QString id = slash < 0 ? rest : rest.left(slash);
    if (id.isEmpty() || id.size() > 128 || hasControlChar(id) || id.contains(QLatin1Char(':'))
        || id.contains(QLatin1Char('?')) || id.contains(QLatin1Char('#'))) {
        return false;
    }
    const QString rawRemote = slash < 0 ? QStringLiteral("/") : rest.mid(slash);
    QString normalized;
    if (!normalizeRemotePath(rawRemote, &normalized, nullptr)) {
        return false;
    }
    if (connectionId) {
        *connectionId = id;
    }
    if (remotePath) {
        *remotePath = normalized;
    }
    return true;
}

QString parentRemotePath(const QString &path)
{
    QString normalized;
    if (!normalizeRemotePath(path, &normalized, nullptr)) {
        return QStringLiteral("/");
    }
    if (normalized == QLatin1String("/")) {
        return normalized;
    }
    const int slash = normalized.lastIndexOf(QLatin1Char('/'));
    if (slash <= 0) {
        return QStringLiteral("/");
    }
    return normalized.left(slash);
}

} // namespace domain
} // namespace miaolan
