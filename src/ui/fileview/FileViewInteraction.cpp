#include "ui/fileview/FileView.h"

#include "infra/PathUtils.h"
#include "ui/fileview/FileListModel.h"
#include "ui/fileview/MillerView.h"

#include <QAbstractItemView>
#include <QDataStream>
#include <QDragEnterEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QEvent>
#include <QItemSelectionModel>
#include <QListView>
#include <QMimeData>
#include <QMouseEvent>
#include <QSet>
#include <QStackedWidget>
#include <QTableView>
#include <QUrl>
#include <QWheelEvent>

#include <algorithm>

namespace miaolan {
namespace ui {

QAbstractItemView *FileView::activeView() const
{
    const int index = m_stack ? m_stack->currentIndex() : 0;
    if (index == 3) {
        return nullptr; // 传输视图下无文件列表，避免文件操作作用于旧选择
    }
    return index == 1 ? static_cast<QAbstractItemView *>(m_icons)
                      : static_cast<QAbstractItemView *>(m_details);
}

QStringList FileView::selectedEntryNames() const
{
    QStringList names;
    QAbstractItemView *view = activeView();
    if (!view || !view->selectionModel()) {
        return names;
    }
    QSet<int> seenRows;
    const QModelIndexList indexes = view->selectionModel()->selectedIndexes();
    for (const QModelIndex &index : indexes) {
        if (!index.isValid() || seenRows.contains(index.row())) {
            continue;
        }
        seenRows.insert(index.row());
        const int entryIndex = m_model->entryIndexAt(index.row());
        if (entryIndex >= 0 && entryIndex < m_model->entries().size()) {
            names.append(m_model->entries().at(entryIndex).name);
        }
    }
    return names;
}

void FileView::setSelectedNames(const QStringList &names)
{
    QAbstractItemView *view = activeView();
    if (!view || !view->selectionModel()) {
        return;
    }
    // 选中项未变化时跳过，避免每次刷新重复清空/重选导致闪烁与滚动。
    QStringList current = selectedEntryNames();
    QStringList target = names;
    std::sort(current.begin(), current.end());
    std::sort(target.begin(), target.end());
    if (current == target) {
        return;
    }
    m_syncingSelection = true;
    view->selectionModel()->clearSelection();
    int firstRow = -1;
    for (const QString &name : names) {
        const int row = m_model->rowForName(name);
        if (row < 0) {
            continue;
        }
        const QModelIndex index = m_model->index(row, 0);
        view->selectionModel()->select(index,
                                       QItemSelectionModel::Select | QItemSelectionModel::Rows);
        if (firstRow < 0) {
            firstRow = row;
        }
    }
    if (firstRow >= 0) {
        const QModelIndex index = m_model->index(firstRow, 0);
        view->selectionModel()->setCurrentIndex(index, QItemSelectionModel::NoUpdate);
        view->scrollTo(index, QAbstractItemView::EnsureVisible);
    }
    m_syncingSelection = false;
}

void FileView::onViewSelectionChanged()
{
    if (!m_syncingSelection) {
        emit selectionChanged();
    }
}

void FileView::setDirectoryPath(const QString &dir)
{
    if (m_model->directoryPath() != dir) {
        playNavigateFade();
    }
    m_model->setDirectoryPath(dir);
    m_miller->setRootPath(dir);
}

void FileView::setDragSourceId(const QString &id)
{
    m_model->setDragSourceId(id);
}

void FileView::handleContextMenu(QAbstractItemView *view, const QPoint &position)
{
    if (!view || !view->selectionModel()) {
        return;
    }
    const QModelIndex index = view->indexAt(position);
    int entryIndex = -1;
    if (index.isValid()) {
        entryIndex = m_model->entryIndexAt(index.row());
        if (entryIndex >= 0 && !view->selectionModel()->isSelected(index)) {
            view->selectionModel()->setCurrentIndex(
                index, QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
        }
    }
    emit contextMenuRequested(view->viewport()->mapToGlobal(position), entryIndex);
}

bool FileView::handleDrop(QAbstractItemView *view, const QMimeData *mime, const QPoint &pos,
                          Qt::KeyboardModifiers modifiers)
{
    if (!mime) {
        return false;
    }
    QStringList paths;
    bool internal = false;
    QString sourceId;
    if (mime->hasFormat(QStringLiteral("application/x-miaolan-paths"))) {
        const QByteArray payload = mime->data(QStringLiteral("application/x-miaolan-paths"));
        QDataStream stream(payload);
        stream >> sourceId >> paths;
        internal = true;
    } else if (mime->hasUrls()) {
        const QList<QUrl> urls = mime->urls();
        for (const QUrl &url : urls) {
            if (!url.isLocalFile()) {
                continue;
            }
            const QString local = path::clean(url.toLocalFile());
            if (!local.isEmpty() && !paths.contains(local)) {
                paths.append(local);
            }
        }
    }
    if (paths.isEmpty()) {
        return false;
    }
    bool copy = true;
    if (modifiers & Qt::ControlModifier) {
        copy = true; // Ctrl：复制
    } else if (modifiers & Qt::ShiftModifier) {
        copy = false; // Shift：移动
    } else {
        // 同面板拖动默认移动，跨面板/外部来源默认复制。
        copy = internal ? (sourceId != m_model->dragSourceId()) : true;
    }

    const QString baseDir = m_model->directoryPath();
    if (baseDir.isEmpty()) {
        return false;
    }
    QString targetDir = baseDir;
    const QModelIndex index = view->indexAt(pos);
    if (index.isValid()) {
        const int entryIndex = m_model->entryIndexAt(index.row());
        if (entryIndex >= 0 && entryIndex < m_model->entries().size()
            && m_model->entries().at(entryIndex).isDir) {
            targetDir = path::child(baseDir, m_model->entries().at(entryIndex).name);
        }
    }
    emit filesDropped(paths, targetDir, copy);
    return true;
}

bool FileView::eventFilter(QObject *watched, QEvent *event)
{
    QAbstractItemView *view = nullptr;
    if (m_details && watched == m_details->viewport()) {
        view = m_details;
    } else if (m_icons && watched == m_icons->viewport()) {
        view = m_icons;
    }
    if (!view) {
        return QWidget::eventFilter(watched, event);
    }

    if (event->type() == QEvent::Wheel) {
        const auto *wheel = static_cast<QWheelEvent *>(event);
        if (wheel && (wheel->modifiers() & Qt::ControlModifier)
            && m_stack->currentIndex() == 1) {
            emit iconSizeWheeled(wheel->angleDelta().y() > 0 ? 1 : -1);
            return true;
        }
    }
    if (event->type() == QEvent::MouseButtonPress) {
        const auto *mouseEvent = static_cast<QMouseEvent *>(event);
        if (mouseEvent && mouseEvent->button() == Qt::BackButton) {
            emit backRequested();
            return true;
        }
        if (mouseEvent && mouseEvent->button() == Qt::ForwardButton) {
            emit forwardRequested();
            return true;
        }
        // 详情视图：点击文件夹左侧三角切换内联展开，不触发选中/双击进入。
        if (mouseEvent && mouseEvent->button() == Qt::LeftButton && view == m_details) {
            const QModelIndex index = m_details->indexAt(mouseEvent->pos());
            if (index.isValid() && index.column() == 0) {
                const int state = m_model->data(index, FileListModel::ExpandStateRole).toInt();
                if (state > 0) {
                    const int depth = m_model->data(index, FileListModel::TreeDepthRole).toInt();
                    // 与 FileItemDelegate 的 PE_IndicatorBranch 绘制区域（3..19）对齐。
                    const int left = m_details->columnViewportPosition(0) + 3 + depth * 16;
                    if (mouseEvent->pos().x() >= left && mouseEvent->pos().x() <= left + 16) {
                        emit expandToggled(
                            m_model->data(index, FileListModel::EntryPathRole).toString());
                        return true;
                    }
                }
            }
        }
    }
    if (event->type() == QEvent::MouseButtonDblClick) {
        const auto *mouseEvent = static_cast<QMouseEvent *>(event);
        if (mouseEvent && !view->indexAt(mouseEvent->pos()).isValid()) {
            emit blankDoubleClicked();
            return true;
        }
    }
    if (event->type() == QEvent::DragEnter || event->type() == QEvent::DragMove) {
        auto *dragEvent = static_cast<QDragMoveEvent *>(event);
        const QMimeData *mime = dragEvent->mimeData();
        const bool acceptable = mime
                                && (mime->hasFormat(QStringLiteral("application/x-miaolan-paths"))
                                    || mime->hasUrls());
        if (acceptable) {
            dragEvent->acceptProposedAction();
            return true;
        }
        return false;
    }
    if (event->type() == QEvent::Drop) {
        auto *dropEvent = static_cast<QDropEvent *>(event);
        if (handleDrop(view, dropEvent->mimeData(), dropEvent->pos(),
                       dropEvent->keyboardModifiers())) {
            dropEvent->acceptProposedAction();
            return true;
        }
        return false;
    }
    return QWidget::eventFilter(watched, event);
}

} // namespace ui
} // namespace miaolan
