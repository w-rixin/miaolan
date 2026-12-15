#include "ui/fileview/FileListModel.h"

#include "domain/FileTypes.h"
#include "domain/ViewTypes.h"
#include "infra/FormatUtils.h"
#include "ui/fileview/IconProvider.h"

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

void FileListModel::setContent(const QList<domain::FileEntry> &entries,
                               const domain::ViewOrder &order, bool hideGroupHeaders)
{
    beginResetModel();
    m_entries = entries;
    m_order = order;
    m_hideGroupHeaders = hideGroupHeaders;
    rebuildRows();
    endResetModel();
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
    case Qt::DisplayRole:
        switch (index.column()) {
        case static_cast<int>(domain::Column::Name):
            return entry.name;
        case static_cast<int>(domain::Column::Size):
            return entry.isDir ? QString() : infra::formatByteSize(entry.size);
        case static_cast<int>(domain::Column::Type):
            return domain::typeDescription(entry);
        case static_cast<int>(domain::Column::Modified):
            return infra::formatModifiedTime(entry.modifiedSecs);
        default:
            return QVariant();
        }
    case Qt::DecorationRole:
        if (index.column() == static_cast<int>(domain::Column::Name)) {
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
            return entry.name;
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

Qt::ItemFlags FileListModel::flags(const QModelIndex &index) const
{
    if (!index.isValid()) {
        return Qt::NoItemFlags;
    }
    if (isGroupRow(index.row())) {
        return Qt::ItemIsEnabled;
    }
    return Qt::ItemIsEnabled | Qt::ItemIsSelectable;
}

} // namespace ui
} // namespace miaolan
