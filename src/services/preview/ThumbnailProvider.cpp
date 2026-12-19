#include "services/preview/ThumbnailProvider.h"

#include "services/preview/ThumbnailCache.h"

#include <QFileInfo>
#include <QImageReader>
#include <QPixmap>
#include <QSize>
#include <QString>

namespace miaolan {
namespace services {

namespace {

// 只对这些扩展名尝试生成缩略图，避免对普通文件做无效的解码尝试。
const char *kImageSuffixes[] = {"png", "jpg", "jpeg", "gif", "bmp", "webp", "tif", "tiff", "svg"};

} // namespace

bool ThumbnailProvider::isImageFile(const QString &name)
{
    const QString suffix = QFileInfo(name).suffix().toLower();
    for (const char *candidate : kImageSuffixes) {
        if (suffix == QString::fromLatin1(candidate)) {
            return true;
        }
    }
    return false;
}

QIcon ThumbnailProvider::thumbnail(const QString &sourcePath, int side)
{
    if (side <= 0 || !isImageFile(sourcePath)) {
        return QIcon();
    }

    QImage cached;
    if (ThumbnailCache::lookup(sourcePath, &cached) && !cached.isNull()) {
        // 缓存中图片可能大于请求尺寸，按 side 再缩放一次（内存操作，代价低）。
        if (cached.width() > side || cached.height() > side) {
            cached = cached.scaled(side, side, Qt::KeepAspectRatio, Qt::SmoothTransformation);
        }
        return QIcon(QPixmap::fromImage(cached));
    }

    QImageReader reader(sourcePath);
    reader.setAutoTransform(true);
    const QSize original = reader.size();
    if (!original.isEmpty() && (original.width() > side * 2 || original.height() > side * 2)) {
        reader.setScaledSize(original.scaled(side * 2, side * 2, Qt::KeepAspectRatio));
    }
    const QImage image = reader.read();
    if (image.isNull()) {
        return QIcon();
    }
    const QImage scaled = image.scaled(side, side, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    ThumbnailCache::store(sourcePath, scaled);
    return QIcon(QPixmap::fromImage(scaled));
}

} // namespace services
} // namespace miaolan
