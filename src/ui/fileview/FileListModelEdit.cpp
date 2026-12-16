#include "ui/fileview/FileListModel.h"

#include "domain/FileEntry.h"
#include "domain/ViewTypes.h"
#include "infra/PathUtils.h"

namespace miaolan {
namespace ui {

Qt::ItemFlags FileListModel::flags(const QModelIndex &index) const
{
    if (!index.isValid()) {
        return Qt::NoItemFlags;
    }
    if (isGroupRow(index.row())) {
        return Qt::ItemIsEnabled;
    }
    const Qt::ItemFlags base = Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsDragEnabled;
    // 名称列可编辑：支持列表内联重命名。
    return index.column() == static_cast<int>(domain::Column::Name)
               ? (base | Qt::ItemIsEditable)
               : base;
}

bool FileListModel::setData(const QModelIndex &index, const QVariant &value, int role)
{
    if (role != Qt::EditRole || !index.isValid() || index.row() < 0
        || index.row() >= m_rows.size()) {
        return false;
    }
    const Row &row = m_rows.at(index.row());
    if (row.entryIndex < 0 || row.entryIndex >= m_entries.size()
        || index.column() != static_cast<int>(domain::Column::Name)) {
        return false;
    }
    const domain::FileEntry &entry = m_entries.at(row.entryIndex);
    const QString newName = value.toString().trimmed();
    if (newName.isEmpty() || newName == entry.name) {
        return false;
    }
    emit renameRequested(path::child(m_directoryPath, entry.name), newName);
    return true;
}

} // namespace ui
} // namespace miaolan
