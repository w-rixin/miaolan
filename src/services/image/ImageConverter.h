#pragma once

#include "domain/ImageConversion.h"

#include <QString>
#include <QStringList>

namespace miaolan {
namespace services {

// 批量图片格式转换：读取源图（自动按 EXIF 方向摆正），按需等比缩放到最长边限制，
// 以 QSaveFile 原子写入目标文件；逐项记录成功/失败，不因单项失败中断整批。
class ImageConverter
{
public:
    static bool convert(const QStringList &sources, const domain::ImageConvertOptions &options,
                        int *succeeded, int *failed, QString *firstError,
                        QString *error = nullptr);
};

} // namespace services
} // namespace miaolan
