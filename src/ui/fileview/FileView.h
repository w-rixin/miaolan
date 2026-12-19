#pragma once

#include "domain/ColumnEntry.h"
#include "domain/ViewTypes.h"
#include "ui/fileview/FileListModel.h"

#include <QPoint>
#include <QStringList>
#include <QVector>
#include <QWidget>

#include <functional>

class QAbstractItemView;
class QEvent;
class QGraphicsOpacityEffect;
class QListView;
class QPropertyAnimation;
class QWidget;
class QResizeEvent;
class QMimeData;
class QStackedWidget;
class QTableView;

namespace miaolan {
namespace commands {
class MetadataController;
}
namespace ui {
class EmptyStateWidget;
class IconGridDelegate;
class MillerView;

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
    // 注入分栏视图的目录数据提供者（命令层实现，UI 不直接做文件 IO）。
    void setMillerEntryProvider(
        std::function<QList<domain::ColumnEntry>(const QString &)> provider);
    // 应用行高（详情视图）与大图标边长；iconSide<=0 时按当前密度取默认。
    void applyViewAppearance(int rowHeight, int iconSide);
    // 设置目录切换淡入开关。
    void setNavigateFade(bool enabled);
    void setSortState(domain::SortField field, domain::SortOrder order);
    void applyColumnLayout(const QVector<int> &widths, const QVector<int> &hiddenColumns);
    // 应用列显示顺序（每个元素为逻辑列索引）；内部用 moveSection 重排表头，不改模型。
    void applyColumnOrder(const QVector<int> &order);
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
    // 表头被用户拖动排序后发出，携带新的列顺序（逻辑列索引序列）。
    void columnOrderChanged(const QVector<int> &order);
    // 点击文件夹展开/折叠三角：携带该文件夹绝对路径。
    void expandToggled(const QString &folderPath);
    void entryActivated(int entryIndex);
    // 双击空白区域（无条目处）：请求返回上一级目录。
    void blankDoubleClicked();
    // 鼠标侧键（后退/前进按钮）。
    void backRequested();
    void forwardRequested();
    // Ctrl+滚轮调整大图标大小：delta>0 放大，<0 缩小。
    void iconSizeWheeled(int delta);
    void selectionChanged();
    void contextMenuRequested(const QPoint &globalPos, int entryIndex);
    void filesDropped(const QStringList &paths, const QString &targetDir, bool copy);
    // 分栏视图：单击文件/双击条目请求打开，双击目录请求进入。
    void millerFileActivated(const QString &path);
    void millerDirectoryActivated(const QString &path);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;

private slots:
    void onModelReset();
    void onDetailsDoubleClicked(const QModelIndex &index);
    void onIconsDoubleClicked(const QModelIndex &index);
    void onHeaderClicked(int section);
    void onHeaderContextMenu(const QPoint &position);
    void onSectionResized(int logicalIndex, int oldSize, int newSize);
    void onViewSelectionChanged();

private:
    static bool isSortableColumn(int column);
    void setupEmptyState();
    void setupFade();
    void playNavigateFade();
    void emitActivated(const QModelIndex &index);
    QAbstractItemView *activeView() const;
    void handleContextMenu(QAbstractItemView *view, const QPoint &position);
    bool handleDrop(QAbstractItemView *view, const QMimeData *mime, const QPoint &pos,
                    Qt::KeyboardModifiers modifiers);

    FileListModel *m_model = nullptr;
    QStackedWidget *m_stack = nullptr;
    QTableView *m_details = nullptr;
    QListView *m_icons = nullptr;
    MillerView *m_miller = nullptr;
    IconGridDelegate *m_iconDelegate = nullptr;
    EmptyStateWidget *m_emptyState = nullptr;
    QWidget *m_fadeOverlay = nullptr;
    QGraphicsOpacityEffect *m_fadeEffect = nullptr;
    QPropertyAnimation *m_fadeAnimation = nullptr;
    bool m_navigateFade = true;
    QVector<int> m_hiddenColumns;
    bool m_applyingColumns = false;
    bool m_syncingSelection = false;
};

} // namespace ui
} // namespace miaolan
