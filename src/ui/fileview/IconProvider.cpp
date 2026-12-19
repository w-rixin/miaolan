#include "ui/fileview/IconProvider.h"

#include "domain/FileTypeRule.h"
#include "domain/FileTypes.h"

#include <QApplication>
#include <QColor>
#include <QImage>
#include <QPixmap>
#include <QHash>
#include <QStyle>

#include <utility>

namespace miaolan {
namespace ui {
namespace {

ThumbnailFetcher &thumbnailFetcherRef()
{
    static ThumbnailFetcher fetcher;
    return fetcher;
}

QIcon fromThemeOrFallback(const QString &themeName, QStyle::StandardPixmap fallback)
{
    QIcon icon = QIcon::fromTheme(themeName);
    if (icon.isNull()) {
        icon = QApplication::style()->standardIcon(fallback);
    }
    return icon;
}

QString themeNameForKind(domain::FileKind kind)
{
    switch (kind) {
    case domain::FileKind::Folder:
        return QStringLiteral("folder");
    case domain::FileKind::Document:
        return QStringLiteral("text-x-generic");
    case domain::FileKind::Image:
        return QStringLiteral("image-x-generic");
    case domain::FileKind::Video:
        return QStringLiteral("video-x-generic");
    case domain::FileKind::Audio:
        return QStringLiteral("audio-x-generic");
    case domain::FileKind::Archive:
        return QStringLiteral("package-x-generic");
    case domain::FileKind::Other:
        break;
    }
    return QStringLiteral("text-x-generic");
}

QStyle::StandardPixmap standardIconForKind(domain::FileKind kind)
{
    switch (kind) {
    case domain::FileKind::Folder:
        return QStyle::SP_DirIcon;
    case domain::FileKind::Image:
        return QStyle::SP_FileDialogContentsView;
    case domain::FileKind::Document:
    case domain::FileKind::Video:
    case domain::FileKind::Audio:
    case domain::FileKind::Archive:
    case domain::FileKind::Other:
        break;
    }
    return QStyle::SP_FileIcon;
}

} // namespace

QIcon folderIcon()
{
    static const QIcon icon = fromThemeOrFallback(QStringLiteral("folder"), QStyle::SP_DirIcon);
    return icon;
}

QIcon emptyFolderIcon()
{
    static const QIcon icon = []() {
        QIcon result;
        const QIcon base = folderIcon();
        static const int sizes[] = {16, 22, 24, 32, 48};
        const QColor purple(0x7e, 0x57, 0xc2);
        for (int size : sizes) {
            const QPixmap source = base.pixmap(size, size);
            if (source.isNull()) {
                continue;
            }
            QImage image = source.toImage().convertToFormat(QImage::Format_ARGB32);
            for (int y = 0; y < image.height(); ++y) {
                QRgb *line = reinterpret_cast<QRgb *>(image.scanLine(y));
                for (int x = 0; x < image.width(); ++x) {
                    const int alpha = qAlpha(line[x]);
                    if (alpha == 0) {
                        continue;
                    }
                    // 按原图灰度调整紫色深浅，保留文件夹褶边层次。
                    const int factor = 90 + qGray(line[x]) * 50 / 255;
                    const QColor tint = purple.lighter(factor);
                    line[x] = qRgba(tint.red(), tint.green(), tint.blue(), alpha);
                }
            }
            const QPixmap tinted = QPixmap::fromImage(image);
            result.addPixmap(tinted, QIcon::Normal, QIcon::Off);
            result.addPixmap(tinted, QIcon::Active, QIcon::Off);
            result.addPixmap(tinted, QIcon::Selected, QIcon::Off);
        }
        if (result.isNull()) {
            return base;
        }
        return result;
    }();
    return icon;
}

QIcon iconFor(const domain::FileEntry &entry)
{
    static QHash<QString, QIcon> cache;
    const domain::FileKind kind = domain::kindOf(entry);
    if (kind == domain::FileKind::Folder) {
        return entry.isEmptyDir ? emptyFolderIcon() : folderIcon();
    }
    domain::FileTypeRule custom;
    if (domain::activeFileTypeRuleForName(entry.name, &custom) && !custom.iconName.isEmpty()) {
        const QString key = QStringLiteral("custom:") + custom.iconName;
        const auto customFound = cache.constFind(key);
        if (customFound != cache.constEnd()) {
            return customFound.value();
        }
        const QIcon customIcon =
            fromThemeOrFallback(custom.iconName, standardIconForKind(custom.kind));
        cache.insert(key, customIcon);
        return customIcon;
    }
    const QString themeName = themeNameForKind(kind);
    const auto found = cache.constFind(themeName);
    if (found != cache.constEnd()) {
        return found.value();
    }
    const QIcon icon = fromThemeOrFallback(themeName, standardIconForKind(kind));
    cache.insert(themeName, icon);
    return icon;
}

void setThumbnailFetcher(ThumbnailFetcher fetcher)
{
    thumbnailFetcherRef() = std::move(fetcher);
}

bool hasThumbnailFetcher()
{
    return static_cast<bool>(thumbnailFetcherRef());
}

QIcon thumbnailFor(const QString &sourcePath, int side)
{
    if (!thumbnailFetcherRef() || sourcePath.isEmpty()) {
        return QIcon();
    }
    return thumbnailFetcherRef()(sourcePath, side);
}

} // namespace ui
} // namespace miaolan
