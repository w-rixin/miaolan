#include "ui/fileview/FileListModel.h"

#include "domain/FileTypeRule.h"
#include "domain/FileTypes.h"
#include "domain/RemoteModels.h"
#include "domain/ViewTypes.h"
#include "ui/fileview/MetadataVisuals.h"
#include "infra/FormatUtils.h"
#include "infra/PathUtils.h"
#include "ui/fileview/IconProvider.h"

#include <QColor>
#include <QIcon>
#include <QDateTime>

namespace miaolan {
namespace ui {

FileListModel::FileListModel(QObject *parent)
    : QAbstractTableModel(parent)
{
}

int FileListModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_rows.size();
}

int FileListModel::columnCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : domain::kColumnCount;
}

QVariant FileListModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_rows.size()) {
        return QVariant();
    }
    const Row &row = m_rows.at(index.row());
    const bool childRow = row.childIndex >= 0;
    if (!childRow && row.entryIndex < 0) {
        if (role == GroupRowRole) {
            return true;
        }
        if (role == GroupTitleRole) {
            if (row.groupIndex >= 0 && row.groupIndex < m_order.groups.size()) {
                return m_order.groups.at(row.groupIndex).title;
            }
            return QString();
        }
        if (role == Qt::DisplayRole && index.column() == 0) {
            if (row.groupIndex >= 0 && row.groupIndex < m_order.groups.size()) {
                return m_order.groups.at(row.groupIndex).title;
            }
        }
        return QVariant();
    }

    const domain::FileEntry *entry = nullptr;
    QString absPath;
    if (childRow) {
        const auto it = m_children.constFind(row.parentPath);
        if (it == m_children.constEnd() || row.childIndex >= it.value().size()) {
            return QVariant();
        }
        entry = &it.value().at(row.childIndex);
        absPath = path::child(row.parentPath, entry->name);
    } else {
        if (row.entryIndex >= m_entries.size()) {
            return QVariant();
        }
        entry = &m_entries.at(row.entryIndex);
        absPath = path::child(m_directoryPath, entry->name);
    }

    if (role == EntryIndexRole) {
        return childRow ? -1 : row.entryIndex;
    }
    if (role == GroupRowRole) {
        return false;
    }
    if (role == TreeDepthRole) {
        return row.depth;
    }
    if (role == ExpandStateRole) {
        if (!entry->isDir) {
            return 0;
        }
        return m_expanded.contains(absPath) ? 2 : 1;
    }
    if (role == EntryPathRole) {
        return absPath;
    }

    switch (role) {
    case MetadataRatingRole:
        return metadataFor(absPath).rating;
    case MetadataTagsRole:
        return metadataFor(absPath).tags;
    case MetadataColorRole:
        return metadataFor(absPath).color;
    case MetadataDescriptionRole:
        return metadataFor(absPath).description;
    case Qt::ForegroundRole: {
        const QColor color = metadataColor(metadataFor(absPath).color);
        if (color.isValid()) {
            return QVariant(color);
        }
        domain::FileTypeRule custom;
        if (domain::activeFileTypeRuleForName(entry->name, &custom) && !custom.color.isEmpty()) {
            const QColor customColor(custom.color);
            if (customColor.isValid()) {
                return QVariant(customColor);
            }
        }
        // 最近 3 天内修改过的文件夹：文件名显示为绿色，便于识别近期使用目录。
        if (entry->isDir && entry->modifiedSecs > 0) {
            const qint64 now = QDateTime::currentSecsSinceEpoch();
            const qint64 window = 3 * 24 * 60 * 60;
            if (entry->modifiedSecs <= now + 60 && now - entry->modifiedSecs <= window) {
                return QVariant(QColor(QStringLiteral("#2e9e4f")));
            }
        }
        return QVariant();
    }
    case Qt::DisplayRole:
        switch (index.column()) {
        case static_cast<int>(domain::Column::Name): {
            const domain::FileMetadata meta = metadataFor(absPath);
            const QString stars = metadataStars(meta.rating);
            return stars.isEmpty() ? entry->name : entry->name + QStringLiteral(" ") + stars;
        }
        case static_cast<int>(domain::Column::Size):
            if (entry->isDir) {
                const auto it = m_folderSizes.constFind(entry->name);
                return it == m_folderSizes.constEnd() ? QString() : infra::formatByteSize(it.value());
            }
            return infra::formatByteSize(entry->size);
        case static_cast<int>(domain::Column::Type):
            return domain::typeDescription(*entry);
        case static_cast<int>(domain::Column::Modified):
            return infra::formatModifiedTime(entry->modifiedSecs);
        default:
            return QVariant();
        }
    case Qt::EditRole:
        return index.column() == static_cast<int>(domain::Column::Name)
                   ? QVariant(childRow ? QString() : entry->name)
                   : QVariant();
    case Qt::DecorationRole:
        if (index.column() == static_cast<int>(domain::Column::Name)) {
            if (entry->isDir) {
                const QString customIcon = metadataFor(absPath).icon;
                if (!customIcon.isEmpty()) {
                    const QIcon icon = QIcon::fromTheme(customIcon);
                    if (!icon.isNull()) {
                        return icon;
                    }
                }
                if (entry->isEmptyDir) {
                    return emptyFolderIcon();
                }
            } else if (hasThumbnailFetcher() && !absPath.isEmpty()
                       && !domain::isRemoteTabPath(absPath)
                       && !absPath.startsWith(QStringLiteral("archive:"))) {
                // 回调内部仅对图片文件生成缩略图，非图片返回空图标后回退主题图标。
                const QIcon thumb = thumbnailFor(absPath, 64);
                if (!thumb.isNull()) {
                    return thumb;
                }
            }
            return iconFor(*entry);
        }
        return QVariant();
    case Qt::TextAlignmentRole:
        if (index.column() == static_cast<int>(domain::Column::Size)) {
            return static_cast<int>(Qt::AlignRight | Qt::AlignVCenter);
        }
        return static_cast<int>(Qt::AlignLeft | Qt::AlignVCenter);
    case Qt::ToolTipRole:
        if (index.column() == static_cast<int>(domain::Column::Name)) {
            return metadataTooltip(entry->name, metadataFor(absPath));
        }
        return QVariant();
    default:
        return QVariant();
    }
}

QVariant FileListModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (orientation != Qt::Horizontal || role != Qt::DisplayRole) {
        return QAbstractTableModel::headerData(section, orientation, role);
    }
    switch (section) {
    case static_cast<int>(domain::Column::Name):
        return tr("名称");
    case static_cast<int>(domain::Column::Size):
        return tr("大小");
    case static_cast<int>(domain::Column::Type):
        return tr("类型");
    case static_cast<int>(domain::Column::Modified):
        return tr("修改时间");
    default:
        return QVariant();
    }
}

} // namespace ui
} // namespace miaolan
