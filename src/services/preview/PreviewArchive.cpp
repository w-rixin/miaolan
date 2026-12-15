#include "services/preview/PreviewProviders.h"

#include "infra/PathUtils.h"
#include "services/filesystem/ArchiveNavigator.h"
#include "services/filesystem/ArchiveReader.h"

#include <QSet>
#include <QStringList>

namespace miaolan {
namespace services {
namespace preview {
namespace {

constexpr qint64 kEntryTextLimit = 1024 * 1024;
constexpr qint64 kEntryImageLimit = 64 * 1024 * 1024;

domain::PreviewData entryUnsupported(const QString &title, const QString &message)
{
    domain::PreviewData data;
    data.kind = domain::PreviewKind::Unsupported;
    data.title = title;
    data.message = message;
    return data;
}

QString suffixOf(const QString &name)
{
    const int dot = name.lastIndexOf(QLatin1Char('.'));
    if (dot <= 0 || dot == name.size() - 1) {
        return QString();
    }
    return name.mid(dot + 1).toLower();
}

bool isImageSuffix(const QString &suffix)
{
    static const QSet<QString> kImages = {
        QStringLiteral("png"), QStringLiteral("jpg"),  QStringLiteral("jpeg"),
        QStringLiteral("gif"), QStringLiteral("bmp"),  QStringLiteral("webp"),
        QStringLiteral("tif"), QStringLiteral("tiff"), QStringLiteral("ico")};
    return kImages.contains(suffix);
}

bool isDocumentSuffix(const QString &suffix)
{
    static const QSet<QString> kDocuments = {
        QStringLiteral("pdf"),  QStringLiteral("docx"), QStringLiteral("xlsx"),
        QStringLiteral("pptx"), QStringLiteral("odt"),  QStringLiteral("ods"),
        QStringLiteral("odp"),  QStringLiteral("doc"),  QStringLiteral("xls"),
        QStringLiteral("ppt")};
    return kDocuments.contains(suffix);
}

} // namespace

domain::PreviewData makeArchiveEntryPreview(const QString &pseudoPath)
{
    const QString title = path::displayName(pseudoPath);
    QString archiveFile;
    QString inner;
    if (!ArchiveNavigator::parsePath(pseudoPath, &archiveFile, &inner)) {
        return entryUnsupported(title, QStringLiteral("无效的压缩包路径"));
    }
    if (inner.isEmpty()) {
        return makeArchivePreview(archiveFile);
    }
    QList<ArchiveEntryInfo> entries;
    QString error;
    if (!ArchiveReader::list(archiveFile, &entries, &error)) {
        return entryUnsupported(title, error);
    }
    bool found = false;
    bool isDir = false;
    qint64 totalSize = 0;
    const QString prefix = inner + QLatin1Char('/');
    for (const ArchiveEntryInfo &item : entries) {
        if (item.path == inner) {
            found = true;
            isDir = item.isDir;
            totalSize = item.size;
            break;
        }
        if (item.path.startsWith(prefix)) {
            found = true;
            isDir = true;
        }
    }
    if (!found) {
        return entryUnsupported(title, QStringLiteral("压缩包内未找到该项目"));
    }
    if (isDir) {
        domain::PreviewData data;
        data.kind = domain::PreviewKind::Empty;
        data.title = title;
        data.message = QStringLiteral("文件夹");
        return data;
    }
    const QString suffix = suffixOf(title);
    if (isImageSuffix(suffix)) {
        QByteArray bytes;
        if (!ArchiveReader::readEntry(archiveFile, inner, kEntryImageLimit, &bytes, &error)) {
            return entryUnsupported(title, error);
        }
        return makeImagePreviewFromBytes(title, bytes);
    }
    if (isDocumentSuffix(suffix)) {
        return entryUnsupported(title, QStringLiteral("压缩包内文档请先解压后预览"));
    }
    QByteArray sample;
    if (!ArchiveReader::readEntry(archiveFile, inner, kEntryTextLimit, &sample, &error)) {
        return entryUnsupported(title, error);
    }
    return makeTextPreviewFromBytes(title, sample, totalSize);
}

} // namespace preview
} // namespace services
} // namespace miaolan
