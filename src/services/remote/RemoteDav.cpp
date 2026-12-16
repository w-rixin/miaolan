#include "services/remote/RemoteDav.h"

#include "services/remote/RemoteClientSupport.h"

#include <QDateTime>
#include <QStringList>
#include <QUrl>
#include <QXmlStreamReader>

#include <curl/curl.h>

namespace miaolan {
namespace services {
namespace RemoteDav {
namespace {

using namespace internal;

size_t davWriteCallback(char *ptr, size_t size, size_t nmemb, void *userdata)
{
    const size_t bytes = size * nmemb;
    if (userdata) {
        static_cast<QByteArray *>(userdata)->append(ptr, static_cast<int>(bytes));
    }
    return bytes;
}

bool performDav(const domain::RemoteConnection &connection, const QString &url,
                const QString &password, const QByteArray &method,
                const QStringList &headerLines, const QString &action, QByteArray *response,
                QString *error)
{
    if (error) {
        error->clear();
    }
    if (!ensureCurl()) {
        return fail(error, QStringLiteral("无法初始化 libcurl"));
    }
    if (url.isEmpty()) {
        return fail(error, QStringLiteral("远程地址无效：请检查主机与协议"));
    }
    CURL *curl = curl_easy_init();
    if (!curl) {
        return fail(error, QStringLiteral("无法初始化 libcurl"));
    }
    struct curl_slist *headers = nullptr;
    for (const QString &line : headerLines) {
        headers = curl_slist_append(headers, line.toUtf8().constData());
    }
    const QByteArray urlBytes = url.toUtf8();
    const QByteArray userBytes = connection.username.toUtf8();
    const QByteArray passBytes = password.toUtf8();
    curl_easy_setopt(curl, CURLOPT_URL, urlBytes.constData());
    applyOptions(curl, connection, userBytes, passBytes);
    curl_easy_setopt(curl, CURLOPT_CUSTOMREQUEST, method.constData());
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, davWriteCallback);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, response);
    if (headers) {
        curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
    }
    const CURLcode rc = curl_easy_perform(curl);
    long status = 0;
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status);
    if (headers) {
        curl_slist_free_all(headers);
    }
    curl_easy_cleanup(curl);
    if (rc != CURLE_OK) {
        return fail(error, QStringLiteral("%1失败：%2").arg(action, curlError(rc)));
    }
    if (status < 200 || status >= 300) {
        return fail(error, QStringLiteral("%1失败：服务器返回 HTTP %2").arg(action).arg(status));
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

qint64 parseHttpDate(const QString &text)
{
    QDateTime dt = QDateTime::fromString(text, Qt::RFC2822Date);
    if (!dt.isValid()) {
        dt = QDateTime::fromString(text, QStringLiteral("ddd, dd MMM yyyy HH:mm:ss 'GMT'"));
    }
    if (!dt.isValid()) {
        return 0;
    }
    dt.setOffsetFromUtc(0);
    return dt.toSecsSinceEpoch();
}

void appendResponseEntry(const QString &href, bool isDir, qint64 size, qint64 mtime,
                         const QString &requestPath, QVector<domain::RemoteEntry> *entries)
{
    if (href.isEmpty() || !entries) {
        return;
    }
    QString decoded;
    const QString lower = href.toLower();
    if (lower.startsWith(QLatin1String("http://")) || lower.startsWith(QLatin1String("https://"))) {
        decoded = QUrl(href).path();
    } else {
        decoded = QUrl::fromPercentEncoding(href.toUtf8());
    }
    QString normalized;
    if (!domain::normalizeRemotePath(decoded, &normalized, nullptr)) {
        return;
    }
    if (normalized == requestPath) {
        return;
    }
    const QString name = normalized.mid(normalized.lastIndexOf(QLatin1Char('/')) + 1);
    if (!domain::isSafeRemoteName(name)) {
        return;
    }
    domain::RemoteEntry entry;
    entry.name = name;
    entry.isDir = isDir;
    entry.size = isDir ? 0 : size;
    entry.mtime = mtime;
    entries->append(entry);
}

} // namespace

QVector<domain::RemoteEntry> parseMultistatus(const QByteArray &xml, const QString &requestPath)
{
    QString requested;
    if (!domain::normalizeRemotePath(requestPath, &requested, nullptr)) {
        requested = QStringLiteral("/");
    }
    QVector<domain::RemoteEntry> entries;
    QXmlStreamReader reader(xml);
    bool inResponse = false;
    QString href;
    bool entryDir = false;
    qint64 entrySize = 0;
    qint64 entryMtime = 0;
    bool inPropstat = false;
    bool inProp = false;
    bool propDir = false;
    qint64 propSize = 0;
    qint64 propMtime = 0;
    QString propStatus;

    while (!reader.atEnd()) {
        const QXmlStreamReader::TokenType token = reader.readNext();
        if (token == QXmlStreamReader::StartElement) {
            const QString name = reader.name().toString();
            if (name == QLatin1String("response")) {
                inResponse = true;
                href.clear();
                entryDir = false;
                entrySize = 0;
                entryMtime = 0;
            } else if (!inResponse) {
                continue;
            } else if (name == QLatin1String("href")) {
                href = reader.readElementText().trimmed();
            } else if (name == QLatin1String("propstat")) {
                inPropstat = true;
                propDir = false;
                propSize = 0;
                propMtime = 0;
                propStatus.clear();
            } else if (inPropstat && name == QLatin1String("prop")) {
                inProp = true;
            } else if (inProp && name == QLatin1String("collection")) {
                propDir = true;
            } else if (inProp && name == QLatin1String("getcontentlength")) {
                propSize = reader.readElementText().trimmed().toLongLong();
            } else if (inProp && name == QLatin1String("getlastmodified")) {
                propMtime = parseHttpDate(reader.readElementText().trimmed());
            } else if (inPropstat && name == QLatin1String("status")) {
                propStatus = reader.readElementText().trimmed();
            }
        } else if (token == QXmlStreamReader::EndElement) {
            const QString name = reader.name().toString();
            if (name == QLatin1String("propstat")) {
                // 仅采纳 200 的 propstat（忽略 404 等缺失属性分组）。
                if (inPropstat
                    && (propStatus.isEmpty() || propStatus.contains(QLatin1String(" 200")))) {
                    entryDir = propDir;
                    entrySize = propSize;
                    entryMtime = propMtime;
                }
                inPropstat = false;
                inProp = false;
            } else if (name == QLatin1String("prop")) {
                inProp = false;
            } else if (name == QLatin1String("response") && inResponse) {
                inResponse = false;
                appendResponseEntry(href, entryDir, entrySize, entryMtime, requested, &entries);
            }
        }
    }
    return entries;
}

bool list(const domain::RemoteConnection &connection, const QString &remotePath,
          const QString &password, QVector<domain::RemoteEntry> *out, QString *error)
{
    if (error) {
        error->clear();
    }
    if (!out) {
        return fail(error, QStringLiteral("目录列表输出参数为空"));
    }
    out->clear();
    if (!validateTarget(connection, error)) {
        return false;
    }
    QString path;
    if (!domain::normalizeRemotePath(remotePath, &path, error)) {
        return false;
    }
    const QString url = directoryUrl(connection, path);
    const QStringList headers = {QStringLiteral("Depth: 1"),
                                 QStringLiteral("Content-Type: application/xml; charset=utf-8")};
    QByteArray response;
    if (!performDav(connection, url, password, QByteArray("PROPFIND"), headers,
                    QStringLiteral("WebDAV 列表"), &response, error)) {
        return false;
    }
    *out = parseMultistatus(response, path);
    return true;
}

bool makeDirectory(const domain::RemoteConnection &connection, const QString &remotePath,
                   const QString &password, QString *error)
{
    if (error) {
        error->clear();
    }
    if (!validateTarget(connection, error)) {
        return false;
    }
    const QString url = domain::makeRemoteUrl(connection, remotePath);
    return performDav(connection, url, password, QByteArray("MKCOL"), QStringList(),
                      QStringLiteral("新建文件夹"), nullptr, error);
}

bool move(const domain::RemoteConnection &connection, const QString &fromPath,
          const QString &toPath, const QString &password, QString *error)
{
    if (error) {
        error->clear();
    }
    if (!validateTarget(connection, error)) {
        return false;
    }
    const QString fromUrl = domain::makeRemoteUrl(connection, fromPath);
    const QString toUrl = domain::makeRemoteUrl(connection, toPath);
    if (fromUrl.isEmpty() || toUrl.isEmpty()) {
        return fail(error, QStringLiteral("远程地址无效：请检查主机与协议"));
    }
    const QStringList headers = {QStringLiteral("Destination: ") + toUrl,
                                 QStringLiteral("Overwrite: T")};
    return performDav(connection, fromUrl, password, QByteArray("MOVE"), headers,
                      QStringLiteral("重命名"), nullptr, error);
}

bool remove(const domain::RemoteConnection &connection, const QString &remotePath,
            const QString &password, QString *error)
{
    if (error) {
        error->clear();
    }
    if (!validateTarget(connection, error)) {
        return false;
    }
    const QString url = domain::makeRemoteUrl(connection, remotePath);
    return performDav(connection, url, password, QByteArray("DELETE"), QStringList(),
                      QStringLiteral("删除"), nullptr, error);
}

} // namespace RemoteDav
} // namespace services
} // namespace miaolan
