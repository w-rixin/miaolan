#pragma once

#include <QString>

namespace miaolan {
namespace domain {

// 图片转换的输出格式（仅包含 Qt 无需额外插件即可写入的常见光栅格式）。
enum class ImageFormat { Png = 0, Jpeg, Bmp };

// 批量图片格式转换选项。
struct ImageConvertOptions {
    ImageFormat format = ImageFormat::Png;
    int quality = 90; // 1–100，仅对 JPEG 等有损格式生效
    int maxDimension = 0; // 0 = 保持原尺寸；否则限制最长边像素 16–16384
    QString outputDir; // 空 = 输出到源文件所在目录
    bool overwrite = false; // 目标文件已存在时是否覆盖
};

bool isValidImageFormat(ImageFormat format);

// Qt 图像写入格式键（png / jpeg / bmp）。
QString imageFormatKey(ImageFormat format);

// 输出文件扩展名（不含点号，png / jpg / bmp）。
QString imageFormatExtension(ImageFormat format);

// 界面显示名称（PNG / JPEG / BMP）。
QString imageFormatTitle(ImageFormat format);

bool imageFormatFromKey(const QString &key, ImageFormat *format);

// 校验并规范化选项：格式合法、质量 1–100、最长边为 0 或 16–16384、
// 输出目录为绝对路径（去尾部斜杠，根目录保留）。
bool normalizeImageConvertOptions(const ImageConvertOptions &raw, ImageConvertOptions *normalized,
                                  QString *error = nullptr);

// 文件名是否属于可参与转换的图片（按扩展名判断，能否解码由转换器再确认）。
bool isConvertibleImageName(const QString &fileName);

// 由源文件名生成输出文件名：保留主文件名，替换为目标格式扩展名。
QString imageOutputName(const QString &sourceFileName, ImageFormat format);

} // namespace domain
} // namespace miaolan
