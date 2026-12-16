#include "services/remote/RemoteClient.h"

#include "services/remote/RemoteClientSupport.h"
#include "services/remote/RemoteDav.h"

#include <QByteArray>

namespace miaolan {
namespace services {
namespace {

using namespace internal;

size_t collectCallback(char *ptr, size_t size, size_t nmemb, void *userdata)
{
    const size_t bytes = size * nmemb;
    auto *buffer = static_cast<QByteArray *>(userdata);
    buffer->append(ptr, static_cast<int>(bytes));
    return bytes;
}

bool fetchBuffer(const QString &url, const domain::RemoteConnection &connection,
                 const QString &password, const QByteArray &customRequest, QByteArray *buffer,
                 QString *error)
{
    CURL *curl = curl_easy_init();
    if (!curl) {
        return fail(error, QStringLiteral("无法初始化 libcurl"));
    }
    const QByteArray urlBytes = url.toUtf8();
    const QByteArray userBytes = connection.username.toUtf8();
    const QByteArray passBytes = password.toUtf8();

    curl_easy_setopt(curl, CURLOPT_URL, urlBytes.constData());
    applyOptions(curl, connection, userBytes, passBytes);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, collectCallback);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, buffer);
    if (!customRequest.isEmpty()) {
        curl_easy_setopt(curl, CURLOPT_CUSTOMREQUEST, customRequest.constData());
    }
    const CURLcode rc = curl_easy_perform(curl);
    curl_easy_cleanup(curl);
    if (rc != CURLE_OK) {
        return fail(error, curlError(rc));
    }
    return true;
}

QString directoryUrl(const domain::RemoteConnection &connection, const QString &path)
{
    QString url = domain::makeRemoteUrl(connection, path);
    if (!url.isEmpty() && !url.endsWith(QLatin1Char('/'))) {
        url += QLatin1Char('/');
    }
    return url;
}

} // namespace

bool RemoteClient::list(const domain::RemoteConnection &connection, const QString &remotePath,
                        const QString &password, QVector<domain::RemoteEntry> *out, QString *error)
{
    if (error) {
        error->clear();
    }
    if (!out) {
        return fail(error, QStringLiteral("目录列表输出参数为空"));
    }
    out->clear();
    if (!ensureCurl()) {
        return fail(error, QStringLiteral("无法初始化 libcurl"));
    }
    if (!validateTarget(connection, error)) {
        return false;
    }
    QString path;
    if (!domain::normalizeRemotePath(remotePath, &path, error)) {
        return false;
    }
    if (domain::isWebDavProtocol(connection.protocol)) {
        return RemoteDav::list(connection, path, password, out, error);
    }
    const QString url = directoryUrl(connection, path);
    if (url.isEmpty()) {
        return fail(error, QStringLiteral("远程地址无效：请检查主机与协议"));
    }

    if (connection.protocol == domain::RemoteProtocol::Sftp) {
        QByteArray buffer;
        if (!fetchBuffer(url, connection, password, QByteArray(), &buffer, error)) {
            if (error) {
                *error = QStringLiteral("SFTP 列表失败：%1").arg(*error);
            }
            return false;
        }
        *out = parseListing(buffer, connection.encoding);
        return true;
    }

    // FTP/FTPS 优先 MLSD（结构化事实），服务器不支持时回退 LIST。
    QByteArray mlsdBuffer;
    QString mlsdError;
    if (fetchBuffer(url, connection, password, QByteArray("MLSD"), &mlsdBuffer, &mlsdError)) {
        *out = parseListing(mlsdBuffer, connection.encoding);
        return true;
    }
    QByteArray listBuffer;
    QString listError;
    if (!fetchBuffer(url, connection, password, QByteArray(), &listBuffer, &listError)) {
        if (error) {
            *error = QStringLiteral("MLSD 失败：%1；LIST 失败：%2").arg(mlsdError, listError);
        }
        return false;
    }
    *out = parseListing(listBuffer, connection.encoding);
    return true;
}

} // namespace services
} // namespace miaolan
