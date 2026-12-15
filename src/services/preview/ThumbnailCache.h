#pragma once

#include <QImage>
#include <QString>

namespace miaolan {
namespace services {

// 缩略图磁盘缓存（freedesktop 风格目录）：key = stat(dev, ino, mtime, size) 的 MD5，
// 写入走 QSaveFile 原子替换；淘汰按最近修改时间（近似 LRU）删除最旧文件直到低于上限。
class ThumbnailCache
{
public:
    static constexpr qint64 kDefaultLimitBytes = 100LL * 1024 * 1024;

    // 每次调用读取 XDG_CACHE_HOME（便于测试隔离），默认 ~/.cache/thumbnails/normal。
    static QString cacheDir();

    // 返回源文件的缓存 key；无法 stat 时返回空串。
    static QString cacheKey(const QString &sourcePath);

    static bool lookup(const QString &sourcePath, QImage *image);
    static bool store(const QString &sourcePath, const QImage &image, QString *error = nullptr);

    // 把目录内 *.png 总量压到 limitBytes 以内，返回删除的文件数量。
    static int evict(const QString &dir, qint64 limitBytes);
    static qint64 totalBytes(const QString &dir);
};

} // namespace services
} // namespace miaolan
