#include "services/remote/RemoteClient.h"

#include "services/remote/RemoteClientSupport.h"

#include <QFile>
#include <QFileInfo>
#include <QIODevice>

#include <cstring>

#include <curl/curl.h>

namespace miaolan {
namespace services {
namespace {

using namespace internal;

struct DownloadSink {
    QIODevice *device = nullptr;
    bool failed = false;
};

size_t writeFileCallback(char *ptr, size_t size, size_t nmemb, void *userdata)
{
    const size_t bytes = size * nmemb;
    auto *sink = static_cast<DownloadSink *>(userdata);
    if (!sink || !sink->device) {
        return 0;
    }
    if (sink->device->write(ptr, static_cast<qint64>(bytes)) != static_cast<qint64>(bytes)) {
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

} // namespace

bool RemoteClient::download(const domain::RemoteConnection &connection, const QString &remotePath,
                            const QString &localFilePath, const QString &password, QString *error,
                            bool resume, const RemoteProgressFn &progress)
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

    const QString partPath = localFilePath + QStringLiteral(".part");
    auto attempt = [&](bool useResume, QString *attemptError) -> bool {
        QFile part(partPath);
        qint64 offset = 0;
        QIODevice::OpenMode mode = QIODevice::WriteOnly | QIODevice::Truncate;
        if (useResume && QFileInfo(partPath).exists() && QFileInfo(partPath).size() > 0) {
            offset = QFileInfo(partPath).size();
            mode = QIODevice::WriteOnly | QIODevice::Append;
        }
        if (!part.open(mode)) {
            return fail(attemptError, QStringLiteral("无法写入本地文件：%1").arg(localFilePath));
        }
        DownloadSink sink;
        sink.device = &part;
        CURL *curl = curl_easy_init();
        if (!curl) {
            part.close();
            return fail(attemptError, QStringLiteral("无法初始化 libcurl"));
        }
        const QByteArray urlBytes = url.toUtf8();
        const QByteArray userBytes = connection.username.toUtf8();
        const QByteArray passBytes = password.toUtf8();
        curl_easy_setopt(curl, CURLOPT_URL, urlBytes.constData());
        applyOptions(curl, connection, userBytes, passBytes);
        if (domain::isWebDavProtocol(connection.protocol)) {
            curl_easy_setopt(curl, CURLOPT_FAILONERROR, 1L);
        }
        if (offset > 0) {
            curl_easy_setopt(curl, CURLOPT_RESUME_FROM_LARGE, static_cast<curl_off_t>(offset));
        }
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, writeFileCallback);
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, &sink);
        ProgressSink progressSink;
        progressSink.fn = &progress;
        progressSink.upload = false;
        applyProgress(curl, &progressSink);
        const CURLcode rc = curl_easy_perform(curl);
        curl_easy_cleanup(curl);
        part.close();
        if (rc != CURLE_OK) {
            return fail(attemptError, QStringLiteral("下载失败：%1").arg(curlError(rc)));
        }
        if (sink.failed) {
            return fail(attemptError, QStringLiteral("写入本地文件失败：%1").arg(localFilePath));
        }
        if (QFileInfo::exists(localFilePath) && !QFile::remove(localFilePath)) {
            return fail(attemptError, QStringLiteral("无法覆盖本地文件：%1").arg(localFilePath));
        }
        if (!QFile::rename(partPath, localFilePath)) {
            return fail(attemptError, QStringLiteral("无法写入本地文件：%1").arg(localFilePath));
        }
        return true;
    };

    QString attemptError;
    if (attempt(resume, &attemptError)) {
        return true;
    }
    // 续传失败（服务器不支持或偏移不匹配）：清除临时文件后从头重试一次。
    if (resume && QFileInfo::exists(partPath)) {
        QFile::remove(partPath);
        attemptError.clear();
        if (attempt(false, &attemptError)) {
            return true;
        }
    }
    return fail(error, attemptError);
}

bool RemoteClient::upload(const domain::RemoteConnection &connection, const QString &localFilePath,
                          const QString &remotePath, const QString &password, QString *error,
                          bool resume, const RemoteProgressFn &progress)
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

    const qint64 localSize = sourceInfo.size();
    qint64 remoteSize = -1;
    // HTTP(S) 的 PUT 不支持断点续传，WebDAV 始终整文件上传。
    if (resume && localSize > 0 && !domain::isWebDavProtocol(connection.protocol)) {
        const QString parent = domain::parentRemotePath(path);
        QVector<domain::RemoteEntry> siblings;
        QString listError;
        if (RemoteClient::list(connection, parent, password, &siblings, &listError)) {
            const QString name = path.mid(path.lastIndexOf(QLatin1Char('/')) + 1);
            for (const domain::RemoteEntry &entry : siblings) {
                if (entry.name == name && !entry.isDir) {
                    remoteSize = entry.size;
                    break;
                }
            }
        }
    }

    auto attempt = [&](qint64 offset, QString *attemptError) -> bool {
        QFile file(localFilePath);
        if (!file.open(QIODevice::ReadOnly)) {
            return fail(attemptError, QStringLiteral("无法读取本地文件：%1").arg(localFilePath));
        }
        if (offset > 0 && !file.seek(offset)) {
            offset = 0;
        }
        CURL *curl = curl_easy_init();
        if (!curl) {
            return fail(attemptError, QStringLiteral("无法初始化 libcurl"));
        }
        const QByteArray urlBytes = url.toUtf8();
        const QByteArray userBytes = connection.username.toUtf8();
        const QByteArray passBytes = password.toUtf8();
        curl_easy_setopt(curl, CURLOPT_URL, urlBytes.constData());
        applyOptions(curl, connection, userBytes, passBytes);
        curl_easy_setopt(curl, CURLOPT_UPLOAD, 1L);
        if (domain::isWebDavProtocol(connection.protocol)) {
            curl_easy_setopt(curl, CURLOPT_FAILONERROR, 1L);
        }
        curl_easy_setopt(curl, CURLOPT_READFUNCTION, readFileCallback);
        curl_easy_setopt(curl, CURLOPT_READDATA, &file);
        curl_easy_setopt(curl, CURLOPT_INFILESIZE_LARGE, static_cast<curl_off_t>(localSize));
        if (offset > 0) {
            curl_easy_setopt(curl, CURLOPT_RESUME_FROM_LARGE, static_cast<curl_off_t>(offset));
        }
        ProgressSink progressSink;
        progressSink.fn = &progress;
        progressSink.upload = true;
        applyProgress(curl, &progressSink);
        const CURLcode rc = curl_easy_perform(curl);
        curl_easy_cleanup(curl);
        if (rc != CURLE_OK) {
            return fail(attemptError, QStringLiteral("上传失败：%1").arg(curlError(rc)));
        }
        return true;
    };

    QString attemptError;
    if (resume && remoteSize > 0 && remoteSize < localSize) {
        if (attempt(remoteSize, &attemptError)) {
            return true;
        }
        attemptError.clear();
    }
    if (!attempt(0, &attemptError)) {
        return fail(error, attemptError);
    }
    return true;
}

} // namespace services
} // namespace miaolan
