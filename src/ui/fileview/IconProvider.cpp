#include "ui/fileview/IconProvider.h"

#include "domain/FileTypeRule.h"
#include "domain/FileTypes.h"

#include <QApplication>
#include <QHash>
#include <QStyle>

namespace miaolan {
namespace ui {
namespace {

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

QIcon iconFor(const domain::FileEntry &entry)
{
    static QHash<QString, QIcon> cache;
    const domain::FileKind kind = domain::kindOf(entry);
    if (kind == domain::FileKind::Folder) {
        return folderIcon();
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

} // namespace ui
} // namespace miaolan
