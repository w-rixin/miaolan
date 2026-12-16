#include "ui/pane/AddressBar.h"

#include <QAction>
#include <QMenu>
#include <QPoint>
#include <QToolButton>

namespace miaolan {
namespace ui {

void AddressBar::setHistoryPaths(const QStringList &back, const QStringList &forward)
{
    m_backPaths = back;
    m_forwardPaths = forward;
}

void AddressBar::showBackHistoryMenu()
{
    showHistoryMenu(m_backButton, m_backPaths);
}

void AddressBar::showForwardHistoryMenu()
{
    showHistoryMenu(m_forwardButton, m_forwardPaths);
}

void AddressBar::showHistoryMenu(QToolButton *button, const QStringList &history)
{
    if (!button) {
        return;
    }
    QMenu menu(this);
    if (history.isEmpty()) {
        QAction *empty = menu.addAction(tr("暂无历史记录"));
        empty->setEnabled(false);
    } else {
        // 栈顶（最近一次）显示在最前。
        for (int i = history.size() - 1; i >= 0; --i) {
            const QString target = history.at(i);
            QAction *action = menu.addAction(target);
            connect(action, &QAction::triggered, this,
                    [this, target]() { emit pathSubmitted(target); });
        }
    }
    menu.exec(button->mapToGlobal(QPoint(0, button->height())));
}

} // namespace ui
} // namespace miaolan
