#include "ui/pane/PaneTabBar.h"

#include <QApplication>
#include <QMouseEvent>
#include <QResizeEvent>
#include <QToolButton>

namespace miaolan {
namespace ui {

PaneTabBar::PaneTabBar(QWidget *parent) : QTabBar(parent)
{
}

void PaneTabBar::setAddButton(QToolButton *button)
{
    m_addButton = button;
    if (m_addButton) {
        m_addButton->setParent(this);
        m_addButton->raise();
    }
    updateAddButtonPosition();
}

void PaneTabBar::updateAddButtonPosition()
{
    if (!m_addButton) {
        return;
    }
    const int buttonWidth = 28;
    int x = 0;
    if (count() > 0) {
        x = tabRect(count() - 1).right() + 1;
    }
    if (x + buttonWidth > width()) {
        x = qMax(0, width() - buttonWidth);
    }
    m_addButton->setGeometry(x, 0, buttonWidth, height());
    m_addButton->raise();
}

void PaneTabBar::resizeEvent(QResizeEvent *event)
{
    QTabBar::resizeEvent(event);
    updateAddButtonPosition();
}

void PaneTabBar::mousePressEvent(QMouseEvent *event)
{
    if (event && event->button() == Qt::LeftButton) {
        m_pressIndex = tabAt(event->pos());
        m_pressPos = event->pos();
        m_dragging = false;
    }
    QTabBar::mousePressEvent(event);
}

void PaneTabBar::mouseMoveEvent(QMouseEvent *event)
{
    if (m_pressIndex >= 0 && event && (event->buttons() & Qt::LeftButton)) {
        if (!m_dragging
            && (event->pos() - m_pressPos).manhattanLength() >= QApplication::startDragDistance()) {
            m_dragging = true;
        }
        if (m_dragging) {
            const int target = tabAt(event->pos());
            if (target >= 0 && target != m_pressIndex) {
                const int from = m_pressIndex;
                m_pressIndex = target;
                emit tabReorderRequested(from, target);
            }
            event->accept();
            return;
        }
    }
    QTabBar::mouseMoveEvent(event);
}

void PaneTabBar::mouseReleaseEvent(QMouseEvent *event)
{
    const int draggedIndex = m_pressIndex;
    const bool wasDragging = m_dragging;
    m_pressIndex = -1;
    m_dragging = false;
    if (wasDragging && draggedIndex >= 0 && event) {
        // 拖动过程中 m_pressIndex 会随排序更新为当前位置，释放点若在本栏外则通知跨栏处理。
        if (!rect().contains(event->pos())) {
            emit tabDroppedOutside(draggedIndex, mapToGlobal(event->pos()));
        }
    }
    QTabBar::mouseReleaseEvent(event);
}

void PaneTabBar::mouseDoubleClickEvent(QMouseEvent *event)
{
    if (event && tabAt(event->pos()) < 0) {
        emit emptyDoubleClicked();
        event->accept();
        return;
    }
    QTabBar::mouseDoubleClickEvent(event);
}

void PaneTabBar::tabLayoutChange()
{
    QTabBar::tabLayoutChange();
    updateAddButtonPosition();
}

} // namespace ui
} // namespace miaolan
