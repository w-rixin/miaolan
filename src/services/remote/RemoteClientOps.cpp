#include "services/remote/RemoteClient.h"
#include "services/remote/RemoteDav.h"

#include <QByteArray>
#include <QStringList>

#include <curl/curl.h>

namespace miaolan {
namespace services {
namespace {

bool fail(QString *error, const QString &message)
{
    if (error) {
        *error = message;
    }
    return false;
}

bool ensureCurl()
{
    static const bool initialized = []() {
        return curl_global_init(CURL_GLOBAL_DEFAULT) == 0;
    }();
    return initialized;
}

QString curlError(CURLcode code)
{
    return QString::fromUtf8(curl_easy_strerror(code));
}

bool validateTarget(const domain::RemoteConnection &connection, QString *error)
{
    if (connection.host.trimmed().isEmpty()) {
        return fail(error, QStringLiteral("远程主机为空"));
    }
    if (connection.protocol == domain::RemoteProtocol::Sftp
        && connection.username.trimmed().isEmpty()) {
        return fail(error, QStringLiteral("SFTP 连接需要填写用户名"));
    }
    return true;
}

void applyOptions(CURL *curl, const domain::RemoteConnection &connection,
                  const QByteArray &userBytes, const QByteArray &passBytes)
{
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 15L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 60L);
    if (connection.protocol != domain::RemoteProtocol::Sftp) {
        curl_easy_setopt(curl, CURLOPT_FTP_USE_EPSV, 1L);
        curl_easy_setopt(curl, CURLOPT_FTPSSLAUTH, CURLFTPAUTH_TLS);
        curl_easy_setopt(curl, CURLOPT_USE_SSL,
                         connection.protocol == domain::RemoteProtocol::Ftps ? CURLUSESSL_ALL
                                                                             : CURLUSESSL_NONE);
    } else {
        curl_easy_setopt(
            curl, CURLOPT_SSH_AUTH_TYPES,
            static_cast<long>(CURLSSH_AUTH_PASSWORD | CURLSSH_AUTH_KEYBOARD | CURLSSH_AUTH_AGENT));
    }
    if (!userBytes.isEmpty()) {
        curl_easy_setopt(curl, CURLOPT_USERNAME, userBytes.constData());
    }
    if (!passBytes.isEmpty()) {
        curl_easy_setopt(curl, CURLOPT_PASSWORD, passBytes.constData());
    }
}

// 通过 FTP/SFTP 的 QUOTE 命令执行目录操作（MKD/RNFR/RNTO/DELE/RMD 或 mkdir/rename/rm/rmdir）。
bool runQuote(const domain::RemoteConnection &connection, const QStringList &commands,
              const QString &password, const QString &action, QString *error)
{
    if (!ensureCurl()) {
        return fail(error, QStringLiteral("无法初始化 libcurl"));
    }
    const QString url = domain::makeRemoteUrl(connection, QStringLiteral("/"));
    if (url.isEmpty()) {
        return fail(error, QStringLiteral("远程地址无效：请检查主机与协议"));
    }
    if (commands.isEmpty()) {
        return fail(error, QStringLiteral("远程命令为空"));
    }
    CURL *curl = curl_easy_init();
    if (!curl) {
        return fail(error, QStringLiteral("无法初始化 libcurl"));
    }
    struct curl_slist *quote = nullptr;
    for (const QString &command : commands) {
        quote = curl_slist_append(quote, command.toUtf8().constData());
    }
    if (!quote) {
        curl_easy_cleanup(curl);
        return fail(error, QStringLiteral("无法初始化 libcurl"));
    }
    const QByteArray urlBytes = url.toUtf8();
    const QByteArray userBytes = connection.username.toUtf8();
    const QByteArray passBytes = password.toUtf8();
    curl_easy_setopt(curl, CURLOPT_URL, urlBytes.constData());
    curl_easy_setopt(curl, CURLOPT_NOBODY, 1L);
    curl_easy_setopt(curl, CURLOPT_QUOTE, quote);
    applyOptions(curl, connection, userBytes, passBytes);
    const CURLcode rc = curl_easy_perform(curl);
    curl_slist_free_all(quote);
    curl_easy_cleanup(curl);
    if (rc != CURLE_OK) {
        return fail(error, QStringLiteral("%1失败：%2").arg(action, curlError(rc)));
    }
    return true;
}

bool normalizeActionPath(const QString &raw, const QString &action, QString *path, QString *error)
{
    if (!domain::normalizeRemotePath(raw, path, error)) {
        return false;
    }
    if (*path == QLatin1String("/")) {
        return fail(error, QStringLiteral("不能对远程根目录执行%1").arg(action));
    }
    return true;
}

} // namespace

bool RemoteClient::makeDirectory(const domain::RemoteConnection &connection,
                                 const QString &remotePath, const QString &password,
                                 QString *error)
{
    if (error) {
        error->clear();
    }
    if (!validateTarget(connection, error)) {
        return false;
    }
    QString path;
    if (!normalizeActionPath(remotePath, QStringLiteral("新建文件夹"), &path, error)) {
        return false;
    }
    if (domain::isWebDavProtocol(connection.protocol)) {
        return RemoteDav::makeDirectory(connection, path, password, error);
    }
    const QString command = connection.protocol == domain::RemoteProtocol::Sftp
                                ? QStringLiteral("mkdir %1").arg(path)
                                : QStringLiteral("MKD %1").arg(path);
    return runQuote(connection, QStringList{command}, password, QStringLiteral("新建文件夹"), error);
}

bool RemoteClient::renameEntry(const domain::RemoteConnection &connection, const QString &fromPath,
                               const QString &toPath, const QString &password, QString *error)
{
    if (error) {
        error->clear();
    }
    if (!validateTarget(connection, error)) {
        return false;
    }
    QString from;
    QString to;
    if (!normalizeActionPath(fromPath, QStringLiteral("重命名"), &from, error)) {
        return false;
    }
    if (!normalizeActionPath(toPath, QStringLiteral("重命名"), &to, error)) {
        return false;
    }
    if (from == to) {
        return fail(error, QStringLiteral("新路径与原路径相同"));
    }
    if (domain::isWebDavProtocol(connection.protocol)) {
        return RemoteDav::move(connection, from, to, password, error);
    }
    QStringList commands;
    if (connection.protocol == domain::RemoteProtocol::Sftp) {
        commands << QStringLiteral("rename %1 %2").arg(from, to);
    } else {
        commands << QStringLiteral("RNFR %1").arg(from) << QStringLiteral("RNTO %1").arg(to);
    }
    return runQuote(connection, commands, password, QStringLiteral("重命名"), error);
}

bool RemoteClient::removeEntry(const domain::RemoteConnection &connection,
                               const QString &remotePath, bool isDirectory, const QString &password,
                               QString *error)
{
    if (error) {
        error->clear();
    }
    if (!validateTarget(connection, error)) {
        return false;
    }
    QString path;
    if (!normalizeActionPath(remotePath, QStringLiteral("删除"), &path, error)) {
        return false;
    }
    if (domain::isWebDavProtocol(connection.protocol)) {
        return RemoteDav::remove(connection, path, password, error);
    }
    QString command;
    if (connection.protocol == domain::RemoteProtocol::Sftp) {
        command = isDirectory ? QStringLiteral("rmdir %1").arg(path)
                              : QStringLiteral("rm %1").arg(path);
    } else {
        command = isDirectory ? QStringLiteral("RMD %1").arg(path)
                              : QStringLiteral("DELE %1").arg(path);
    }
    return runQuote(connection, QStringList{command}, password, QStringLiteral("删除"), error);
}

} // namespace services
} // namespace miaolan
