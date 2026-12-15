#include "services/preview/ThumbnailCache.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QStringList>

#include <algorithm>
#include <cstdlib>
#include <sys/stat.h>

namespace miaolan {
namespace services {

QString ThumbnailCache::cacheDir()
{
    const char *env = ::getenv("XDG_CACHE_HOME");
    QString base = env ? QString::fromLocal8Bit(env) : QString();
    if (base.isEmpty()) {
        base = QDir::homePath() + QStringLiteral("/.cache");
    }
    return base + QStringLiteral("/thumbnails/normal");
}

QString ThumbnailCache::cacheKey(const QString &sourcePath)
{
    struct stat status {};
    const QByteArray encoded = QFile::encodeName(sourcePath);
    if (::stat(encoded.constData(), &status) != 0) {
        return QString();
    }
    const QString signature = QStringLiteral("%1:%2:%3:%4:%5")
                                  .arg(static_cast<qulonglong>(status.st_dev))
                                  .arg(static_cast<qulonglong>(status.st_ino))
                                  .arg(static_cast<qint64>(status.st_mtim.tv_sec))
                                  .arg(static_cast<qint64>(status.st_mtim.tv_nsec))
                                  .arg(static_cast<qint64>(status.st_size));
    return QString::fromLatin1(
        QCryptographicHash::hash(signature.toUtf8(), QCryptographicHash::Md5).toHex());
}

bool ThumbnailCache::lookup(const QString &sourcePath, QImage *image)
{
    const QString key = cacheKey(sourcePath);
    if (key.isEmpty()) {
        return false;
    }
    const QString path = cacheDir() + QLatin1Char('/') + key + QStringLiteral(".png");
    QImage loaded;
    if (!loaded.load(path)) {
        return false;
    }
    // 命中时更新修改时间，近似 LRU。
    QFile cacheFile(path);
    if (cacheFile.open(QIODevice::ReadOnly)) {
        cacheFile.setFileTime(QDateTime::currentDateTime(), QFileDevice::FileModificationTime);
    }
    if (image) {
        *image = loaded;
    }
    return true;
}

bool ThumbnailCache::store(const QString &sourcePath, const QImage &image, QString *error)
{
    const QString key = cacheKey(sourcePath);
    if (key.isEmpty() || image.isNull()) {
        if (error) {
            *error = QStringLiteral("无法生成缩略图缓存");
        }
        return false;
    }
    const QString dir = cacheDir();
    if (!QDir().mkpath(dir)) {
        if (error) {
            *error = QStringLiteral("无法创建缩略图缓存目录：%1").arg(dir);
        }
        return false;
    }
    const QString path = dir + QLatin1Char('/') + key + QStringLiteral(".png");
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        if (error) {
            *error = QStringLiteral("无法写入缩略图缓存：%1").arg(file.errorString());
        }
        return false;
    }
    if (!image.save(&file, "PNG")) {
        file.cancelWriting();
        if (error) {
            *error = QStringLiteral("缩略图编码失败");
        }
        return false;
    }
    if (!file.commit()) {
        if (error) {
            *error = QStringLiteral("缩略图缓存提交失败：%1").arg(file.errorString());
        }
        return false;
    }
    evict(dir, kDefaultLimitBytes);
    return true;
}

qint64 ThumbnailCache::totalBytes(const QString &dir)
{
    qint64 total = 0;
    const QFileInfoList files =
        QDir(dir).entryInfoList(QStringList{QStringLiteral("*.png")}, QDir::Files);
    for (const QFileInfo &info : files) {
        total += info.size();
    }
    return total;
}

int ThumbnailCache::evict(const QString &dir, qint64 limitBytes)
{
    const QFileInfoList files =
        QDir(dir).entryInfoList(QStringList{QStringLiteral("*.png")}, QDir::Files);
    QList<QFileInfo> ordered;
    ordered.reserve(files.size());
    qint64 total = 0;
    for (const QFileInfo &info : files) {
        ordered.append(info);
        total += info.size();
    }
    std::sort(ordered.begin(), ordered.end(), [](const QFileInfo &left, const QFileInfo &right) {
        if (left.lastModified() != right.lastModified()) {
            return left.lastModified() < right.lastModified();
        }
        return left.fileName() < right.fileName();
    });
    int removed = 0;
    for (const QFileInfo &info : ordered) {
        if (total <= limitBytes) {
            break;
        }
        const qint64 size = info.size();
        if (QFile::remove(info.absoluteFilePath())) {
            total -= size;
            ++removed;
        }
    }
    return removed;
}

} // namespace services
} // namespace miaolan
