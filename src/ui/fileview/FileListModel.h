#pragma once

#include "domain/FileEntry.h"
#include "domain/FileMetadata.h"
#include "domain/ViewOrder.h"

#include <QAbstractTableModel>
#include <QHash>
#include <QList>
#include <QStringList>
#include <QVector>

class QMimeData;

namespace miaolan {
namespace commands {
class MetadataController;
}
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
        MetadataRatingRole,
        MetadataTagsRole,
        MetadataColorRole,
        MetadataDescriptionRole,
    };

    struct Row {
        int entryIndex = -1; // 组头行为 -1
        int groupIndex = -1;
    };

    explicit FileListModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    int columnCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    // 内联重命名提交：不直接改条目，发出 renameRequested 交由命令层执行。
    bool setData(const QModelIndex &index, const QVariant &value,
                 int role = Qt::EditRole) override;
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
    void setDirectoryPath(const QString &dir);
    QString directoryPath() const { return m_directoryPath; }
    void setDragSourceId(const QString &id) { m_dragSourceId = id; }
    QString dragSourceId() const { return m_dragSourceId; }

    // 元数据（标签/星级/颜色/描述）：由 MetadataController 按绝对路径查询，变更时刷新整表。
    void setMetadataController(commands::MetadataController *metadata);
    void refreshMetadata();

    // 目录大小的后台统计结果（按条目名）：仅影响大小列显示，不参与排序。
    void setFolderSize(const QString &name, qint64 bytes);
    void clearFolderSizes();

    QStringList mimeTypes() const override;
    QMimeData *mimeData(const QModelIndexList &indexes) const override;
    Qt::DropActions supportedDragActions() const override;

signals:
    // 列表内联重命名提交（源项目完整路径 + 新名称）。
    void renameRequested(const QString &path, const QString &newName);

private:
    void rebuildRows();
    domain::FileMetadata metadataFor(const domain::FileEntry &entry) const;

    QList<domain::FileEntry> m_entries;
    domain::ViewOrder m_order;
    QVector<Row> m_rows;
    QString m_directoryPath;
    QString m_dragSourceId;
    bool m_hideGroupHeaders = false;
    commands::MetadataController *m_metadata = nullptr;
    QHash<QString, qint64> m_folderSizes;
};

} // namespace ui
} // namespace miaolan
