#include "services/remote/RemoteClient.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>

#include <cstring>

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

size_t collectCallback(char *ptr, size_t size, size_t nmemb, void *userdata)
{
    const size_t bytes = size * nmemb;
    auto *buffer = static_cast<QByteArray *>(userdata);
    buffer->append(ptr, static_cast<int>(bytes));
    return bytes;
}

struct DownloadSink {
    QSaveFile *file = nullptr;
    bool failed = false;
};

size_t writeFileCallback(char *ptr, size_t size, size_t nmemb, void *userdata)
{
    const size_t bytes = size * nmemb;
    auto *sink = static_cast<DownloadSink *>(userdata);
    if (!sink || !sink->file) {
        return 0;
    }
    if (sink->file->write(ptr, static_cast<qint64>(bytes)) != static_cast<qint64>(bytes)) {
        sink->failed = true;
        return 0;
    }
    return bytes;
}

size_t readFileCallback(char *ptr, size_t size, size_t nmemb, void *userdata)
{
    auto *file = static_cast<QFile *>(userdata);
    if (!file) {
        return 0;
    }
    const qint64 want = static_cast<qint64>(size * nmemb);
    const QByteArray chunk = file->read(want);
    if (chunk.isEmpty()) {
        return 0;
    }
    const size_t bytes = static_cast<size_t>(chunk.size());
    memcpy(ptr, chunk.constData(), bytes);
    return bytes;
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
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 120L);
    curl_easy_setopt(curl, CURLOPT_LOW_SPEED_LIMIT, 1L);
    curl_easy_setopt(curl, CURLOPT_LOW_SPEED_TIME, 30L);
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

bool RemoteClient::download(const domain::RemoteConnection &connection, const QString &remotePath,
                            const QString &localFilePath, const QString &password, QString *error)
{
    if (error) {
        error->clear();
    }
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
    if (path == QLatin1String("/")) {
        return fail(error, QStringLiteral("不能下载远程根目录"));
    }
    const QString url = domain::makeRemoteUrl(connection, path);
    if (url.isEmpty()) {
        return fail(error, QStringLiteral("远程地址无效：请检查主机与协议"));
    }
    if (localFilePath.trimmed().isEmpty()) {
        return fail(error, QStringLiteral("本地保存路径为空"));
    }
    const QFileInfo targetInfo(localFilePath);
    if (!QFileInfo(targetInfo.absolutePath()).isDir()) {
        return fail(error, QStringLiteral("本地目录不存在：%1").arg(targetInfo.absolutePath()));
    }

    QSaveFile file(localFilePath);
    if (!file.open(QIODevice::WriteOnly)) {
        return fail(error, QStringLiteral("无法写入本地文件：%1").arg(localFilePath));
    }
    DownloadSink sink;
    sink.file = &file;

    CURL *curl = curl_easy_init();
    if (!curl) {
        file.cancelWriting();
        return fail(error, QStringLiteral("无法初始化 libcurl"));
    }
    const QByteArray urlBytes = url.toUtf8();
    const QByteArray userBytes = connection.username.toUtf8();
    const QByteArray passBytes = password.toUtf8();
    curl_easy_setopt(curl, CURLOPT_URL, urlBytes.constData());
    applyOptions(curl, connection, userBytes, passBytes);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, writeFileCallback);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &sink);
    const CURLcode rc = curl_easy_perform(curl);
    curl_easy_cleanup(curl);
    if (rc != CURLE_OK) {
        file.cancelWriting();
        return fail(error, QStringLiteral("下载失败：%1").arg(curlError(rc)));
    }
    if (sink.failed || !file.commit()) {
        file.cancelWriting();
        return fail(error, QStringLiteral("写入本地文件失败：%1").arg(localFilePath));
    }
    return true;
}

bool RemoteClient::upload(const domain::RemoteConnection &connection, const QString &localFilePath,
                          const QString &remotePath, const QString &password, QString *error)
{
    if (error) {
        error->clear();
    }
    if (!ensureCurl()) {
        return fail(error, QStringLiteral("无法初始化 libcurl"));
    }
    if (!validateTarget(connection, error)) {
        return false;
    }
    const QFileInfo sourceInfo(localFilePath);
    if (!sourceInfo.exists() || !sourceInfo.isFile()) {
        return fail(error, QStringLiteral("本地文件不存在：%1").arg(localFilePath));
    }
    QString path;
    if (!domain::normalizeRemotePath(remotePath, &path, error)) {
        return false;
    }
    if (path == QLatin1String("/")) {
        return fail(error, QStringLiteral("远程目标路径无效"));
    }
    const QString url = domain::makeRemoteUrl(connection, path);
    if (url.isEmpty()) {
        return fail(error, QStringLiteral("远程地址无效：请检查主机与协议"));
    }

    QFile file(localFilePath);
    if (!file.open(QIODevice::ReadOnly)) {
        return fail(error, QStringLiteral("无法读取本地文件：%1").arg(localFilePath));
    }
    CURL *curl = curl_easy_init();
    if (!curl) {
        return fail(error, QStringLiteral("无法初始化 libcurl"));
    }
    const QByteArray urlBytes = url.toUtf8();
    const QByteArray userBytes = connection.username.toUtf8();
    const QByteArray passBytes = password.toUtf8();
    curl_easy_setopt(curl, CURLOPT_URL, urlBytes.constData());
    applyOptions(curl, connection, userBytes, passBytes);
    curl_easy_setopt(curl, CURLOPT_UPLOAD, 1L);
    curl_easy_setopt(curl, CURLOPT_READFUNCTION, readFileCallback);
    curl_easy_setopt(curl, CURLOPT_READDATA, &file);
    curl_easy_setopt(curl, CURLOPT_INFILESIZE_LARGE, static_cast<curl_off_t>(file.size()));
    const CURLcode rc = curl_easy_perform(curl);
    curl_easy_cleanup(curl);
    if (rc != CURLE_OK) {
        return fail(error, QStringLiteral("上传失败：%1").arg(curlError(rc)));
    }
    return true;
}

} // namespace services
} // namespace miaolan
