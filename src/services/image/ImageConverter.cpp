#include "services/image/ImageConverter.h"

#include <QDir>
#include <QFileInfo>
#include <QImage>
#include <QImageReader>
#include <QImageWriter>
#include <QSaveFile>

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

QString recordFailure(QString *firstError, const QString &name, const QString &reason)
{
    const QString text = QStringLiteral("%1：%2").arg(name, reason);
    if (firstError && firstError->isEmpty()) {
        *firstError = text;
    }
    return text;
}

} // namespace

bool ImageConverter::convert(const QStringList &sources, const domain::ImageConvertOptions &raw,
                             int *succeeded, int *failed, QString *firstError, QString *error)
{
    if (succeeded) {
        *succeeded = 0;
    }
    if (failed) {
        *failed = 0;
    }
    if (firstError) {
        firstError->clear();
    }
    if (error) {
        error->clear();
    }
    if (sources.isEmpty()) {
        return fail(error, QStringLiteral("未选择要转换的图片"));
    }
    domain::ImageConvertOptions options;
    if (!domain::normalizeImageConvertOptions(raw, &options, error)) {
        return false;
    }
    const QString formatKey = domain::imageFormatKey(options.format);
    if (!QImageWriter::supportedImageFormats().contains(formatKey.toLatin1())) {
        return fail(error, QStringLiteral("当前环境不支持写入 %1 格式图片")
                               .arg(domain::imageFormatTitle(options.format)));
    }

    int okCount = 0;
    int failCount = 0;
    QString first;
    QString lastDir;
    for (const QString &source : sources) {
        const QFileInfo info(source);
        if (!domain::isConvertibleImageName(info.fileName())) {
            ++failCount;
            recordFailure(&first, info.fileName(), QStringLiteral("不是支持的图片文件"));
            continue;
        }
        QImageReader reader(source);
        reader.setAutoTransform(true);
        if (!reader.canRead()) {
            ++failCount;
            const QString reason = reader.errorString();
            recordFailure(&first, info.fileName(),
                          QStringLiteral("无法解码（%1）")
                              .arg(reason.isEmpty() ? QStringLiteral("未知格式") : reason));
            continue;
        }
        QImage image = reader.read();
        if (image.isNull()) {
            ++failCount;
            const QString reason = reader.errorString();
            recordFailure(&first, info.fileName(),
                          QStringLiteral("读取失败（%1）")
                              .arg(reason.isEmpty() ? QStringLiteral("未知错误") : reason));
            continue;
        }
        if (options.maxDimension > 0
            && (image.width() > options.maxDimension || image.height() > options.maxDimension)) {
            image = image.scaled(options.maxDimension, options.maxDimension, Qt::KeepAspectRatio,
                                 Qt::SmoothTransformation);
        }
        const QString outDir = options.outputDir.isEmpty() ? info.absolutePath()
                                                            : options.outputDir;
        if (outDir != lastDir) {
            if (!QDir().mkpath(outDir)) {
                ++failCount;
                recordFailure(&first, outDir, QStringLiteral("无法创建输出目录"));
                continue;
            }
            lastDir = outDir;
        }
        const QString outName = domain::imageOutputName(info.fileName(), options.format);
        const QString outPath = QDir(outDir).absoluteFilePath(outName);
        if (outPath != info.absoluteFilePath() && QFileInfo::exists(outPath)
            && !options.overwrite) {
            ++failCount;
            recordFailure(&first, outName, QStringLiteral("目标文件已存在"));
            continue;
        }
        QSaveFile file(outPath);
        if (!file.open(QIODevice::WriteOnly)) {
            ++failCount;
            recordFailure(&first, outName, QStringLiteral("无法写入目标文件"));
            continue;
        }
        QImageWriter writer(&file, formatKey.toLatin1());
        writer.setQuality(options.quality);
        if (!writer.write(image)) {
            const QString reason = writer.errorString();
            file.cancelWriting();
            ++failCount;
            recordFailure(&first, outName,
                          QStringLiteral("写入失败（%1）")
                              .arg(reason.isEmpty() ? QStringLiteral("未知错误") : reason));
            continue;
        }
        if (!file.commit()) {
            ++failCount;
            recordFailure(&first, outName, QStringLiteral("保存目标文件失败"));
            continue;
        }
        ++okCount;
    }
    if (succeeded) {
        *succeeded = okCount;
    }
    if (failed) {
        *failed = failCount;
    }
    if (firstError) {
        *firstError = first;
    }
    return true;
}

} // namespace services
} // namespace miaolan
