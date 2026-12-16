#include "domain/ImageConversion.h"

#include <QSet>
#include <QStringList>

namespace miaolan {
namespace domain {
namespace {

constexpr int kMinQuality = 1;
constexpr int kMaxQuality = 100;
constexpr int kMinDimension = 16;
constexpr int kMaxDimension = 16384;
constexpr int kMaxPathLength = 4096;

bool fail(QString *error, const QString &message)
{
    if (error) {
        *error = message;
    }
    return false;
}

bool hasControlChar(const QString &text)
{
    for (const QChar ch : text) {
        const ushort code = ch.unicode();
        if (code < 0x20 || code == 0x7f) {
            return true;
        }
    }
    return false;
}

} // namespace

bool isValidImageFormat(ImageFormat format)
{
    switch (format) {
    case ImageFormat::Png:
    case ImageFormat::Jpeg:
    case ImageFormat::Bmp:
        return true;
    }
    return false;
}

QString imageFormatKey(ImageFormat format)
{
    switch (format) {
    case ImageFormat::Png:
        return QStringLiteral("png");
    case ImageFormat::Jpeg:
        return QStringLiteral("jpeg");
    case ImageFormat::Bmp:
        return QStringLiteral("bmp");
    }
    return QStringLiteral("png");
}

QString imageFormatExtension(ImageFormat format)
{
    switch (format) {
    case ImageFormat::Png:
        return QStringLiteral("png");
    case ImageFormat::Jpeg:
        return QStringLiteral("jpg");
    case ImageFormat::Bmp:
        return QStringLiteral("bmp");
    }
    return QStringLiteral("png");
}

QString imageFormatTitle(ImageFormat format)
{
    switch (format) {
    case ImageFormat::Png:
        return QStringLiteral("PNG");
    case ImageFormat::Jpeg:
        return QStringLiteral("JPEG");
    case ImageFormat::Bmp:
        return QStringLiteral("BMP");
    }
    return QStringLiteral("PNG");
}

bool imageFormatFromKey(const QString &key, ImageFormat *format)
{
    if (!format) {
        return false;
    }
    const QString lower = key.trimmed().toLower();
    if (lower == QLatin1String("png")) {
        *format = ImageFormat::Png;
        return true;
    }
    if (lower == QLatin1String("jpeg") || lower == QLatin1String("jpg")) {
        *format = ImageFormat::Jpeg;
        return true;
    }
    if (lower == QLatin1String("bmp")) {
        *format = ImageFormat::Bmp;
        return true;
    }
    return false;
}

bool normalizeImageConvertOptions(const ImageConvertOptions &raw, ImageConvertOptions *normalized,
                                  QString *error)
{
    if (!normalized) {
        return fail(error, QStringLiteral("输出参数为空"));
    }
    if (!isValidImageFormat(raw.format)) {
        return fail(error, QStringLiteral("目标图片格式无效"));
    }
    if (raw.quality < kMinQuality || raw.quality > kMaxQuality) {
        return fail(error, QStringLiteral("图片质量必须在 %1 到 %2 之间")
                               .arg(kMinQuality)
                               .arg(kMaxQuality));
    }
    if (raw.maxDimension != 0
        && (raw.maxDimension < kMinDimension || raw.maxDimension > kMaxDimension)) {
        return fail(error, QStringLiteral("最长边限制必须在 %1 到 %2 像素之间（0 表示不缩放）")
                               .arg(kMinDimension)
                               .arg(kMaxDimension));
    }
    ImageConvertOptions result;
    result.format = raw.format;
    result.quality = raw.quality;
    result.maxDimension = raw.maxDimension;
    result.overwrite = raw.overwrite;

    QString dir = raw.outputDir.trimmed();
    while (dir.size() > 1 && dir.endsWith(QLatin1Char('/'))) {
        dir.chop(1);
    }
    if (!dir.isEmpty()) {
        if (dir.size() > kMaxPathLength) {
            return fail(error, QStringLiteral("输出目录路径过长"));
        }
        if (!dir.startsWith(QLatin1Char('/'))) {
            return fail(error, QStringLiteral("输出目录必须是绝对路径"));
        }
        if (hasControlChar(dir)) {
            return fail(error, QStringLiteral("输出目录包含无效字符"));
        }
    }
    result.outputDir = dir;
    *normalized = result;
    if (error) {
        error->clear();
    }
    return true;
}

bool isConvertibleImageName(const QString &fileName)
{
    static const QSet<QString> kSources = {
        QStringLiteral("png"),  QStringLiteral("jpg"),  QStringLiteral("jpeg"),
        QStringLiteral("gif"),  QStringLiteral("bmp"),  QStringLiteral("webp"),
        QStringLiteral("tif"),  QStringLiteral("tiff"), QStringLiteral("ico"),
        QStringLiteral("ppm"),  QStringLiteral("pgm"),  QStringLiteral("pbm"),
        QStringLiteral("xpm")};
    const int dot = fileName.lastIndexOf(QLatin1Char('.'));
    if (dot <= 0 || dot == fileName.size() - 1) {
        return false;
    }
    return kSources.contains(fileName.mid(dot + 1).toLower());
}

QString imageOutputName(const QString &sourceFileName, ImageFormat format)
{
    const int dot = sourceFileName.lastIndexOf(QLatin1Char('.'));
    const QString base = dot > 0 ? sourceFileName.left(dot) : sourceFileName;
    return base + QLatin1Char('.') + imageFormatExtension(format);
}

} // namespace domain
} // namespace miaolan
