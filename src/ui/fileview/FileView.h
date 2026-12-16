#pragma once

#include "domain/ViewTypes.h"
#include "ui/fileview/FileListModel.h"

#include <QPoint>
#include <QStringList>
#include <QVector>
#include <QWidget>

class QAbstractItemView;
class QEvent;
class QListView;
class QMimeData;
class QStackedWidget;
class QTableView;

namespace miaolan {
namespace commands {
class MetadataController;
}
namespace ui {

// 文件视图容器：详细信息（QTableView，支持组头/列配置/排序点击）与大图标（QListView）两页共用同一模型。
// 选择同步（文件名集合）、右键菜单与拖放由独立交互文件处理。
class FileView : public QWidget
{
    Q_OBJECT

public:
    explicit FileView(QWidget *parent = nullptr);

    FileListModel *model() const { return m_model; }
    QTableView *detailsView() const { return m_details; }
    QListView *iconsView() const { return m_icons; }

    void setViewMode(domain::ViewMode mode);
    void setSortState(domain::SortField field, domain::SortOrder order);
    void applyColumnLayout(const QVector<int> &widths, const QVector<int> &hiddenColumns);
    int selectedEntryCount() const;

    QStringList selectedEntryNames() const;
    void setSelectedNames(const QStringList &names);
    // 进入列表内联重命名（按文件名定位行并开始编辑）；不可编辑或找不到返回 false。
    bool beginRenameByName(const QString &name);
    void setDirectoryPath(const QString &dir);
    void setDragSourceId(const QString &id);
    void setMetadataController(commands::MetadataController *metadata);
    void refreshMetadata();

signals:
    void sortRequested(domain::SortField field);
    void columnWidthChanged(int column, int width);
    void columnVisibilityChanged(int column, bool hidden);
    void entryActivated(int entryIndex);
    // 双击空白区域（无条目处）：请求返回上一级目录。
    void blankDoubleClicked();
    // 鼠标侧键（后退/前进按钮）。
    void backRequested();
    void forwardRequested();
    void selectionChanged();
    void contextMenuRequested(const QPoint &globalPos, int entryIndex);
    void filesDropped(const QStringList &paths, const QString &targetDir, bool copy);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private slots:
    void onDetailsDoubleClicked(const QModelIndex &index);
    void onIconsDoubleClicked(const QModelIndex &index);
    void onHeaderClicked(int section);
    void onHeaderContextMenu(const QPoint &position);
    void onSectionResized(int logicalIndex, int oldSize, int newSize);
    void onViewSelectionChanged();

private:
    static bool isSortableColumn(int column);
    void emitActivated(const QModelIndex &index);
    QAbstractItemView *activeView() const;
    void handleContextMenu(QAbstractItemView *view, const QPoint &position);
    bool handleDrop(QAbstractItemView *view, const QMimeData *mime, const QPoint &pos,
                    Qt::KeyboardModifiers modifiers);

    FileListModel *m_model = nullptr;
    QStackedWidget *m_stack = nullptr;
    QTableView *m_details = nullptr;
    QListView *m_icons = nullptr;
    QVector<int> m_hiddenColumns;
    bool m_applyingColumns = false;
    bool m_syncingSelection = false;
};

} // namespace ui
} // namespace miaolan
