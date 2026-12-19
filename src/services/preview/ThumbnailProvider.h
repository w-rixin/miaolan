#pragma once

#include <QIcon>
#include <QImage>
#include <QString>

namespace miaolan {
namespace services {

// 图片缩略图提供者：先查 ThumbnailCache 磁盘缓存，命中则返回 QIcon；
// 未命中时用 QImageReader 等比缩小到 side 后写入缓存。仅处理可解码的图片文件。
// 生成的缩略图按 side 归一化到缓存键，避免不同尺寸互相污染。
class ThumbnailProvider
{
public:
    // 尝试为图片文件生成缩略图；成功返回有效 QIcon，失败返回空 QIcon。
    static QIcon thumbnail(const QString &sourcePath, int side);

    // 判断文件扩展名是否值得尝试生成缩略图（图片类）。
    static bool isImageFile(const QString &name);
};

} // namespace services
} // namespace miaolan
