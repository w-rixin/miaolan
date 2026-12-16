#include "ui/tree/FolderTreeWidget.h"

#include "ui/tree/FolderTreeModel.h"

#include <QAbstractItemView>
#include <QStringList>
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
    connect(m_treeModel, &QAbstractItemModel::rowsInserted, this, [this]() {
        if (!m_pendingPath.isEmpty()) {
            tryReveal();
        }
    });

    // 默认展开根节点 "/"（首次展开会触发后台枚举）
    const QModelIndex rootIndex = m_treeModel->index(0, 0);
    if (rootIndex.isValid()) {
        expand(rootIndex);
        setCurrentIndex(rootIndex);
    }
}

void FolderTreeWidget::setCurrentPath(const QString &path)
{
    m_pendingPath = path;
    tryReveal();
}

void FolderTreeWidget::tryReveal()
{
    if (m_pendingPath.isEmpty()) {
        return;
    }
    QModelIndex index = m_treeModel->indexForPath(m_pendingPath);
    if (index.isValid()) {
        for (QModelIndex parent = index.parent(); parent.isValid(); parent = parent.parent()) {
            expand(parent);
        }
        setCurrentIndex(index);
        scrollTo(index, QAbstractItemView::PositionAtCenter);
        m_pendingPath.clear();
        return;
    }
    // 逐级展开已加载的祖先以触发懒加载，子节点到达后由 rowsInserted 再次尝试。
    const QStringList segments =
        m_pendingPath.split(QLatin1Char('/'), QString::SkipEmptyParts);
    QString ancestor = QStringLiteral("/");
    QModelIndex ancestorIndex = m_treeModel->indexForPath(ancestor);
    if (ancestorIndex.isValid()) {
        expand(ancestorIndex);
    }
    for (const QString &segment : segments) {
        ancestor = ancestor == QStringLiteral("/") ? ancestor + segment
                                                   : ancestor + QLatin1Char('/') + segment;
        const QModelIndex next = m_treeModel->indexForPath(ancestor);
        if (!next.isValid()) {
            break;
        }
        expand(next);
        ancestorIndex = next;
    }
    Q_UNUSED(ancestorIndex);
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
