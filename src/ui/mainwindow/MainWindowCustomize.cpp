#include "ui/mainwindow/MainWindow.h"

#include "commands/CommandRegistry.h"
#include "commands/ToolbarController.h"
#include "ui/dialogs/ShortcutSettingsDialog.h"
#include "ui/dialogs/ToolbarSettingsDialog.h"

#include <QAction>
#include <QToolBar>
#include <QtAlgorithms>

namespace miaolan {
namespace ui {

void MainWindow::buildToolBar()
{
    m_toolBar = addToolBar(tr("主工具栏"));
    m_toolBar->setObjectName(QStringLiteral("mainToolBar"));
    m_toolBar->setMovable(false);
    rebuildToolBar();
}

void MainWindow::rebuildToolBar()
{
    if (!m_toolBar || !m_commands) {
        return;
    }
    const QList<QAction *> previous = m_toolBar->actions();
    for (QAction *action : previous) {
        m_toolBar->removeAction(action);
    }
    qDeleteAll(m_toolBarSeparators);
    m_toolBarSeparators.clear();

    const QStringList ids = m_toolbarCustom ? m_toolbarCustom->items() : QStringList();
    for (const QString &id : ids) {
        if (id == commands::ToolbarController::separator()) {
            auto *separator = new QAction(this);
            separator->setSeparator(true);
            m_toolBarSeparators.append(separator);
            m_toolBar->addAction(separator);
        } else if (m_commands->hasCommand(id)) {
            m_toolBar->addAction(bindCommand(id));
        }
    }
}

void MainWindow::openShortcutSettings()
{
    if (!m_shortcuts) {
        return;
    }
    ShortcutSettingsDialog dialog(m_shortcuts, this);
    dialog.exec();
}

void MainWindow::openToolbarSettings()
{
    if (!m_toolbarCustom) {
        return;
    }
    ToolbarSettingsDialog dialog(m_toolbarCustom, this);
    dialog.exec();
}

} // namespace ui
} // namespace miaolan
