#include "ui/mainwindow/MainWindow.h"

#include "commands/AppearanceController.h"

#include <QAction>
#include <QActionGroup>
#include <QMenu>

namespace miaolan {
namespace ui {

void MainWindow::registerAppearanceMenu(QMenu *viewMenu)
{
    if (!viewMenu || !m_appearance) {
        return;
    }
    QMenu *themeMenu = viewMenu->addMenu(tr("外观(&T)"));
    themeMenu->setToolTip(tr("切换界面主题，立即生效并保存"));

    m_appearanceGroup = new QActionGroup(this);
    m_appearanceGroup->setExclusive(true);

    QAction *systemAction = themeMenu->addAction(tr("跟随系统"));
    systemAction->setData(static_cast<int>(domain::ThemeMode::System));
    systemAction->setToolTip(tr("沿用系统/UKUI 原生配色（默认）"));
    QAction *lightAction = themeMenu->addAction(tr("亮色"));
    lightAction->setData(static_cast<int>(domain::ThemeMode::Light));
    QAction *darkAction = themeMenu->addAction(tr("暗色"));
    darkAction->setData(static_cast<int>(domain::ThemeMode::Dark));

    const QList<QAction *> actions{systemAction, lightAction, darkAction};
    for (QAction *action : actions) {
        action->setCheckable(true);
        m_appearanceGroup->addAction(action);
    }

    connect(m_appearanceGroup, &QActionGroup::triggered, this, [this](QAction *action) {
        if (action && m_appearance) {
            m_appearance->setMode(static_cast<domain::ThemeMode>(action->data().toInt()));
        }
    });
    connect(m_appearance, &commands::AppearanceController::themeChanged, this,
            &MainWindow::syncAppearanceMenu);
    syncAppearanceMenu();
}

void MainWindow::syncAppearanceMenu()
{
    if (!m_appearanceGroup || !m_appearance) {
        return;
    }
    const int current = static_cast<int>(m_appearance->mode());
    const QList<QAction *> actions = m_appearanceGroup->actions();
    for (QAction *action : actions) {
        action->setChecked(action->data().toInt() == current);
    }
}

} // namespace ui
} // namespace miaolan
