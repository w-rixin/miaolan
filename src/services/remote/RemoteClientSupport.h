#pragma once

#include "services/remote/RemoteClient.h"

#include <QString>

#include <curl/curl.h>

namespace miaolan {
namespace services {
namespace internal {

inline bool fail(QString *error, const QString &message)
{
    if (error) {
        *error = message;
    }
    return false;
}

// 全局只初始化一次 libcurl；所有远程实现文件共用此入口。
inline bool ensureCurl()
{
    static const bool initialized = []() {
        return curl_global_init(CURL_GLOBAL_DEFAULT) == 0;
    }();
    return initialized;
}

inline QString curlError(CURLcode code)
{
    return QString::fromUtf8(curl_easy_strerror(code));
}

inline bool validateTarget(const domain::RemoteConnection &connection, QString *error)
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

inline void applyOptions(CURL *curl, const domain::RemoteConnection &connection,
                         const QByteArray &userBytes, const QByteArray &passBytes)
{
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 15L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 120L);
    curl_easy_setopt(curl, CURLOPT_LOW_SPEED_LIMIT, 1L);
    curl_easy_setopt(curl, CURLOPT_LOW_SPEED_TIME, 30L);
    if (domain::isWebDavProtocol(connection.protocol)) {
        // WebDAV 走 HTTP(S)，不设置 FTP/SSH 专用选项。
    } else if (connection.protocol != domain::RemoteProtocol::Sftp) {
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

struct ProgressSink {
    const RemoteProgressFn *fn = nullptr;
    bool upload = false;
};

inline int xferInfoCallback(void *userdata, curl_off_t dltotal, curl_off_t dlnow,
                            curl_off_t ultotal, curl_off_t ulnow)
{
    auto *sink = static_cast<ProgressSink *>(userdata);
    if (sink && sink->fn && *sink->fn) {
        const qint64 total = static_cast<qint64>(sink->upload ? ultotal : dltotal);
        const qint64 done = static_cast<qint64>(sink->upload ? ulnow : dlnow);
        (*sink->fn)(done, total);
    }
    return 0;
}

inline void applyProgress(CURL *curl, ProgressSink *sink)
{
    if (sink && sink->fn && *sink->fn) {
        curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L);
        curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION, xferInfoCallback);
        curl_easy_setopt(curl, CURLOPT_XFERINFODATA, sink);
    }
}

} // namespace internal
} // namespace services
} // namespace miaolan
