#pragma once

#include "domain/FileEntry.h"
#include "domain/ViewOrder.h"

#include <QAbstractTableModel>
#include <QList>
#include <QVector>

namespace miaolan {
namespace ui {

// 文件列表模型：持有条目与不可变可见顺序快照；分组时在条目行前插入组头行。
class FileListModel : public QAbstractTableModel
{
    Q_OBJECT

public:
    enum Role {
        EntryIndexRole = Qt::UserRole + 1,
        GroupRowRole,
        GroupTitleRole,
    };

    struct Row {
        int entryIndex = -1; // 组头行为 -1
        int groupIndex = -1;
    };

    explicit FileListModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    int columnCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QVariant headerData(int section, Qt::Orientation orientation,
                        int role = Qt::DisplayRole) const override;
    Qt::ItemFlags flags(const QModelIndex &index) const override;

    // 替换整个快照（entries 与 order 必须匹配）；hideGroupHeaders 用于大图标视图。
    void setContent(const QList<domain::FileEntry> &entries, const domain::ViewOrder &order,
                    bool hideGroupHeaders);

    const QList<domain::FileEntry> &entries() const { return m_entries; }
    bool isGroupRow(int row) const;
    int entryIndexAt(int row) const;

private:
    void rebuildRows();

    QList<domain::FileEntry> m_entries;
    domain::ViewOrder m_order;
    QVector<Row> m_rows;
    bool m_hideGroupHeaders = false;
};

} // namespace ui
} // namespace miaolan
