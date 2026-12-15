#include "services/preview/PreviewProviders.h"

#include "infra/PathUtils.h"
#include "services/filesystem/ArchiveReader.h"

#include <QBuffer>
#include <QImageReader>
#include <QSize>

namespace miaolan {
namespace services {
namespace preview {

domain::PreviewData makeImagePreview(const QString &path)
{
    const QString title = path::displayName(path);
    QImageReader reader(path);
    reader.setAutoTransform(true);
    const QSize original = reader.size();
    if (original.isValid() && (original.width() > 1600 || original.height() > 1600)) {
        reader.setScaledSize(original.scaled(1600, 1600, Qt::KeepAspectRatio));
    }
    const QImage image = reader.read();
    if (image.isNull()) {
        domain::PreviewData data;
        data.kind = domain::PreviewKind::Unsupported;
        data.title = title;
        data.message = QStringLiteral("无法解码图片：%1").arg(reader.errorString());
        return data;
    }
    domain::PreviewData data;
    data.kind = domain::PreviewKind::Image;
    data.title = title;
    data.image = image;
    if (image.width() * image.height() >= 12 * 1024 * 1024) {
        data.message = QStringLiteral("大图已缩小显示");
    }
    return data;
}

domain::PreviewData makeImagePreviewFromBytes(const QString &title, const QByteArray &data)
{
    QBuffer buffer;
    buffer.setData(data);
    if (!buffer.open(QIODevice::ReadOnly)) {
        domain::PreviewData result;
        result.kind = domain::PreviewKind::Unsupported;
        result.title = title;
        result.message = QStringLiteral("无法解码图片");
        return result;
    }
    QImageReader reader(&buffer);
    reader.setAutoTransform(true);
    const QSize original = reader.size();
    if (original.isValid() && (original.width() > 1600 || original.height() > 1600)) {
        reader.setScaledSize(original.scaled(1600, 1600, Qt::KeepAspectRatio));
    }
    const QImage image = reader.read();
    domain::PreviewData result;
    result.title = title;
    if (image.isNull()) {
        result.kind = domain::PreviewKind::Unsupported;
        result.message = QStringLiteral("无法解码图片：%1").arg(reader.errorString());
        return result;
    }
    result.kind = domain::PreviewKind::Image;
    result.image = image;
    if (image.width() * image.height() >= 12 * 1024 * 1024) {
        result.message = QStringLiteral("大图已缩小显示");
    }
    return result;
}

domain::PreviewData makeArchivePreview(const QString &path)
{
    const QString title = path::displayName(path);
    QList<ArchiveEntryInfo> entries;
    QString error;
    if (!ArchiveReader::list(path, &entries, &error)) {
        domain::PreviewData data;
        data.kind = domain::PreviewKind::Unsupported;
        data.title = title;
        data.message = error;
        return data;
    }
    const int limit = 500;
    domain::PreviewData data;
    data.kind = domain::PreviewKind::FileList;
    data.title = title;
    for (int index = 0; index < entries.size() && index < limit; ++index) {
        const ArchiveEntryInfo &entry = entries.at(index);
        domain::PreviewFileItem item;
        item.name = entry.path;
        item.size = entry.size;
        item.isDir = entry.isDir;
        data.files.append(item);
    }
    if (entries.size() > limit) {
        data.message = QStringLiteral("共 %1 项，仅显示前 %2 项").arg(entries.size()).arg(limit);
    }
    return data;
}

} // namespace preview
} // namespace services
} // namespace miaolan
