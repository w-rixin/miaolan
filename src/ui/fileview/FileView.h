#pragma once

#include "domain/ViewTypes.h"
#include "ui/fileview/FileListModel.h"

#include <QVector>
#include <QWidget>

class QListView;
class QStackedWidget;
class QTableView;

namespace miaolan {
namespace ui {

// 文件视图容器：详细信息（QTableView，支持组头/列配置/排序点击）与大图标（QListView）两页共用同一模型。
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

signals:
    void sortRequested(domain::SortField field);
    void columnWidthChanged(int column, int width);
    void columnVisibilityChanged(int column, bool hidden);
    void entryActivated(int entryIndex);

private slots:
    void onDetailsDoubleClicked(const QModelIndex &index);
    void onIconsDoubleClicked(const QModelIndex &index);
    void onHeaderClicked(int section);
    void onHeaderContextMenu(const QPoint &position);
    void onSectionResized(int logicalIndex, int oldSize, int newSize);

private:
    static bool isSortableColumn(int column);
    void emitActivated(const QModelIndex &index);

    FileListModel *m_model = nullptr;
    QStackedWidget *m_stack = nullptr;
    QTableView *m_details = nullptr;
    QListView *m_icons = nullptr;
    QVector<int> m_hiddenColumns;
    bool m_applyingColumns = false;
};

} // namespace ui
} // namespace miaolan
