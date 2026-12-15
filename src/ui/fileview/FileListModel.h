#pragma once

#include "domain/FileEntry.h"
#include "domain/ViewOrder.h"

#include <QAbstractTableModel>
#include <QList>
#include <QStringList>
#include <QVector>

class QMimeData;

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
    int rowForEntryIndex(int entryIndex) const;
    int rowForName(const QString &name) const;

    // 拖放：条目的绝对路径由当前目录 + 名称拼出；自定义 MIME 携带来源面板与路径列表。
    void setDirectoryPath(const QString &dir) { m_directoryPath = dir; }
    QString directoryPath() const { return m_directoryPath; }
    void setDragSourceId(const QString &id) { m_dragSourceId = id; }
    QString dragSourceId() const { return m_dragSourceId; }

    QStringList mimeTypes() const override;
    QMimeData *mimeData(const QModelIndexList &indexes) const override;
    Qt::DropActions supportedDragActions() const override;

private:
    void rebuildRows();

    QList<domain::FileEntry> m_entries;
    domain::ViewOrder m_order;
    QVector<Row> m_rows;
    QString m_directoryPath;
    QString m_dragSourceId;
    bool m_hideGroupHeaders = false;
};

} // namespace ui
} // namespace miaolan
