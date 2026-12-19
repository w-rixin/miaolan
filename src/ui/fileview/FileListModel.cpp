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
#include <QDataStream>
#include <QIODevice>
#include <QMimeData>
#include <QSet>
#include <QUrl>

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

void FileListModel::rebuildRows()
{
    m_rows.clear();
    if (m_hideGroupHeaders || !m_order.hasGroupTitles()) {
        m_rows.reserve(m_order.order.size());
        for (int entryIndex : m_order.order) {
            Row row;
            row.entryIndex = entryIndex;
            m_rows.append(row);
        }
        return;
    }

    for (int groupIndex = 0; groupIndex < m_order.groups.size(); ++groupIndex) {
        const domain::ViewGroup &group = m_order.groups.at(groupIndex);
        Row header;
        header.groupIndex = groupIndex;
        m_rows.append(header);
        const int end = qMin(group.end, m_order.order.size());
        for (int i = group.begin; i < end; ++i) {
            Row row;
            row.entryIndex = m_order.order.at(i);
            row.groupIndex = groupIndex;
            m_rows.append(row);
        }
    }
}

bool FileListModel::isGroupRow(int row) const
{
    return row >= 0 && row < m_rows.size() && m_rows.at(row).entryIndex < 0;
}

int FileListModel::entryIndexAt(int row) const
{
    if (row < 0 || row >= m_rows.size()) {
        return -1;
    }
    return m_rows.at(row).entryIndex;
}

int FileListModel::rowForEntryIndex(int entryIndex) const
{
    if (entryIndex < 0) {
        return -1;
    }
    for (int row = 0; row < m_rows.size(); ++row) {
        if (m_rows.at(row).entryIndex == entryIndex) {
            return row;
        }
    }
    return -1;
}

int FileListModel::rowForName(const QString &name) const
{
    for (int index = 0; index < m_entries.size(); ++index) {
        if (m_entries.at(index).name == name) {
            return rowForEntryIndex(index);
        }
    }
    return -1;
}

QStringList FileListModel::mimeTypes() const
{
    return QStringList{QStringLiteral("text/uri-list"), QStringLiteral("text/plain"),
                       QStringLiteral("application/x-miaolan-paths")};
}

QMimeData *FileListModel::mimeData(const QModelIndexList &indexes) const
{
    QStringList paths;
    QSet<int> seenRows;
    for (const QModelIndex &index : indexes) {
        if (!index.isValid() || seenRows.contains(index.row())) {
            continue;
        }
        seenRows.insert(index.row());
        const int entryIndex = entryIndexAt(index.row());
        if (entryIndex < 0 || entryIndex >= m_entries.size() || m_directoryPath.isEmpty()) {
            continue;
        }
        paths.append(path::child(m_directoryPath, m_entries.at(entryIndex).name));
    }
    if (paths.isEmpty()) {
        return nullptr;
    }
    auto *mime = new QMimeData();
    QList<QUrl> urls;
    for (const QString &item : paths) {
        // 远程伪路径不是本地文件，仅通过内部负载传递，避免外部程序收到无效 URL。
        if (!domain::isRemoteTabPath(item)) {
            urls.append(QUrl::fromLocalFile(item));
        }
    }
    if (!urls.isEmpty()) {
        mime->setUrls(urls);
    }
    mime->setText(paths.join(QLatin1Char('\n')));
    QByteArray payload;
    QDataStream stream(&payload, QIODevice::WriteOnly);
    stream << m_dragSourceId << paths;
    mime->setData(QStringLiteral("application/x-miaolan-paths"), payload);
    return mime;
}

Qt::DropActions FileListModel::supportedDragActions() const
{
    return Qt::CopyAction | Qt::MoveAction;
}

QVariant FileListModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_rows.size()) {
        return QVariant();
    }
    const Row &row = m_rows.at(index.row());
    if (row.entryIndex < 0) {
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

    if (row.entryIndex >= m_entries.size()) {
        return QVariant();
    }
    const domain::FileEntry &entry = m_entries.at(row.entryIndex);
    if (role == EntryIndexRole) {
        return row.entryIndex;
    }
    if (role == GroupRowRole) {
        return false;
    }

    switch (role) {
    case MetadataRatingRole:
        return metadataFor(entry).rating;
    case MetadataTagsRole:
        return metadataFor(entry).tags;
    case MetadataColorRole:
        return metadataFor(entry).color;
    case MetadataDescriptionRole:
        return metadataFor(entry).description;
    case Qt::ForegroundRole: {
        const QColor color = metadataColor(metadataFor(entry).color);
        if (color.isValid()) {
            return QVariant(color);
        }
        domain::FileTypeRule custom;
        if (domain::activeFileTypeRuleForName(entry.name, &custom) && !custom.color.isEmpty()) {
            const QColor customColor(custom.color);
            if (customColor.isValid()) {
                return QVariant(customColor);
            }
        }
        // 最近 3 天内修改过的文件夹：文件名显示为绿色，便于识别近期使用目录。
        if (entry.isDir && entry.modifiedSecs > 0) {
            const qint64 now = QDateTime::currentSecsSinceEpoch();
            const qint64 window = 3 * 24 * 60 * 60;
            if (entry.modifiedSecs <= now + 60 && now - entry.modifiedSecs <= window) {
                return QVariant(QColor(QStringLiteral("#2e9e4f")));
            }
        }
        return QVariant();
    }
    case Qt::DisplayRole:
        switch (index.column()) {
        case static_cast<int>(domain::Column::Name): {
            const domain::FileMetadata meta = metadataFor(entry);
            const QString stars = metadataStars(meta.rating);
            return stars.isEmpty() ? entry.name : entry.name + QStringLiteral(" ") + stars;
        }
        case static_cast<int>(domain::Column::Size):
            if (entry.isDir) {
                const auto it = m_folderSizes.constFind(entry.name);
                return it == m_folderSizes.constEnd() ? QString() : infra::formatByteSize(it.value());
            }
            return infra::formatByteSize(entry.size);
        case static_cast<int>(domain::Column::Type):
            return domain::typeDescription(entry);
        case static_cast<int>(domain::Column::Modified):
            return infra::formatModifiedTime(entry.modifiedSecs);
        default:
            return QVariant();
        }
    case Qt::EditRole:
        return index.column() == static_cast<int>(domain::Column::Name) ? QVariant(entry.name) : QVariant();
    case Qt::DecorationRole:
        if (index.column() == static_cast<int>(domain::Column::Name)) {
            if (entry.isDir) {
                const QString customIcon = metadataFor(entry).icon;
                if (!customIcon.isEmpty()) {
                    const QIcon icon = QIcon::fromTheme(customIcon);
                    if (!icon.isNull()) {
                        return icon;
                    }
                }
                if (entry.isEmptyDir) {
                    return emptyFolderIcon();
                }
            } else if (hasThumbnailFetcher() && !m_directoryPath.isEmpty()
                       && !domain::isRemoteTabPath(m_directoryPath)
                       && !m_directoryPath.startsWith(QStringLiteral("archive:"))) {
                // 回调内部仅对图片文件生成缩略图，非图片返回空图标后回退主题图标。
                const QString imagePath = path::child(m_directoryPath, entry.name);
                const QIcon thumb = thumbnailFor(imagePath, 64);
                if (!thumb.isNull()) {
                    return thumb;
                }
            }
            return iconFor(entry);
        }
        return QVariant();
    case Qt::TextAlignmentRole:
        if (index.column() == static_cast<int>(domain::Column::Size)) {
            return static_cast<int>(Qt::AlignRight | Qt::AlignVCenter);
        }
        return static_cast<int>(Qt::AlignLeft | Qt::AlignVCenter);
    case Qt::ToolTipRole:
        if (index.column() == static_cast<int>(domain::Column::Name)) {
            return metadataTooltip(entry.name, metadataFor(entry));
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
