#include "ui/tree/FolderTreeWidget.h"

#include "ui/tree/FolderTreeModel.h"

#include <QAbstractItemView>
#include <QHeaderView>

namespace miaolan {
namespace ui {

FolderTreeWidget::FolderTreeWidget(commands::TreeController *source, QWidget *parent)
    : QTreeView(parent)
{
    m_treeModel = new FolderTreeModel(source, this);
    setModel(m_treeModel);
    setHeaderHidden(true);
    setUniformRowHeights(true);
    setAnimated(false);
    setIndentation(14);
    setEditTriggers(QAbstractItemView::NoEditTriggers);
    setSelectionMode(QAbstractItemView::SingleSelection);
    setExpandsOnDoubleClick(false);
    setMinimumWidth(140);

    connect(this, &QTreeView::clicked, this, &FolderTreeWidget::onClicked);

    // 默认展开根节点 "/"（首次展开会触发后台枚举）
    const QModelIndex rootIndex = m_treeModel->index(0, 0);
    if (rootIndex.isValid()) {
        expand(rootIndex);
        setCurrentIndex(rootIndex);
    }
}

void FolderTreeWidget::onClicked(const QModelIndex &index)
{
    if (!index.isValid() || index.column() != 0) {
        return;
    }
    const QString path = m_treeModel->pathForIndex(index);
    if (!path.isEmpty()) {
        emit pathActivated(path);
    }
}

} // namespace ui
} // namespace miaolan
