#include "ui/pane/PaneTabBar.h"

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

void PaneTabBar::tabLayoutChange()
{
    QTabBar::tabLayoutChange();
    updateAddButtonPosition();
}

} // namespace ui
} // namespace miaolan
