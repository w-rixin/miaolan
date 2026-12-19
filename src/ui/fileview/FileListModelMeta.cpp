#include "ui/fileview/FileListModel.h"

#include "commands/MetadataController.h"
#include "domain/FileEntry.h"
#include "domain/FileMetadata.h"
#include "domain/ViewTypes.h"
#include "infra/PathUtils.h"

namespace miaolan {
namespace ui {
namespace {

// 新旧快照的可见行结构是否一致（顺序、名称与分组相同）：一致时原地更新数据，
// 不重置模型，避免后台刷新时滚动位置跳回顶部与列表闪烁。
bool sameRowLayout(const QList<domain::FileEntry> &oldEntries, const domain::ViewOrder &oldOrder,
                   const QList<domain::FileEntry> &newEntries, const domain::ViewOrder &newOrder)
{
    if (oldOrder.order.size() != newOrder.order.size()
        || oldOrder.groups.size() != newOrder.groups.size()) {
        return false;
    }
    for (int index = 0; index < oldOrder.order.size(); ++index) {
        const int oldIndex = oldOrder.order.at(index);
        const int newIndex = newOrder.order.at(index);
        if (oldIndex < 0 || newIndex < 0 || oldIndex >= oldEntries.size()
            || newIndex >= newEntries.size()
            || oldEntries.at(oldIndex).name != newEntries.at(newIndex).name) {
            return false;
        }
    }
    for (int group = 0; group < oldOrder.groups.size(); ++group) {
        const domain::ViewGroup &a = oldOrder.groups.at(group);
        const domain::ViewGroup &b = newOrder.groups.at(group);
        if (a.title != b.title || a.begin != b.begin || a.end != b.end) {
            return false;
        }
    }
    return true;
}

} // namespace

void FileListModel::setContent(const QList<domain::FileEntry> &entries,
                               const domain::ViewOrder &order, bool hideGroupHeaders)
{
    if (m_hideGroupHeaders == hideGroupHeaders
        && sameRowLayout(m_entries, m_order, entries, order)) {
        m_entries = entries;
        m_order = order;
        rebuildRows();
        if (!m_rows.isEmpty()) {
            emit dataChanged(index(0, 0), index(m_rows.size() - 1, columnCount() - 1));
        }
        return;
    }
    beginResetModel();
    m_entries = entries;
    m_order = order;
    m_hideGroupHeaders = hideGroupHeaders;
    rebuildRows();
    endResetModel();
}

void FileListModel::setDirectoryPath(const QString &dir)
{
    if (m_directoryPath != dir) {
        m_directoryPath = dir;
        m_folderSizes.clear();
    }
}

void FileListModel::setFolderSize(const QString &name, qint64 bytes)
{
    m_folderSizes.insert(name, bytes);
    const int row = rowForName(name);
    if (row >= 0) {
        const QModelIndex cell = index(row, static_cast<int>(domain::Column::Size));
        emit dataChanged(cell, cell, QVector<int>{Qt::DisplayRole});
    }
}

void FileListModel::clearFolderSizes()
{
    if (m_folderSizes.isEmpty()) {
        return;
    }
    m_folderSizes.clear();
    if (!m_rows.isEmpty()) {
        emit dataChanged(index(0, 0), index(m_rows.size() - 1, columnCount() - 1),
                         QVector<int>{Qt::DisplayRole});
    }
}

void FileListModel::setMetadataController(commands::MetadataController *metadata)
{
    m_metadata = metadata;
    refreshMetadata();
}

void FileListModel::refreshMetadata()
{
    if (m_rows.isEmpty()) {
        return;
    }
    emit dataChanged(index(0, 0), index(m_rows.size() - 1, columnCount() - 1),
                     QVector<int>{Qt::DisplayRole, Qt::ForegroundRole, Qt::ToolTipRole,
                                  MetadataRatingRole, MetadataTagsRole, MetadataColorRole,
                                  MetadataDescriptionRole});
}

domain::FileMetadata FileListModel::metadataFor(const QString &absPath) const
{
    if (!m_metadata || absPath.isEmpty()) {
        return domain::FileMetadata();
    }
    return m_metadata->metadataFor(absPath);
}

void FileListModel::setExpansion(const QHash<QString, QList<domain::FileEntry>> &children,
                                 const QSet<QString> &expanded)
{
    m_children = children;
    m_expanded = expanded;
    beginResetModel();
    rebuildRows();
    endResetModel();
}

} // namespace ui
} // namespace miaolan
