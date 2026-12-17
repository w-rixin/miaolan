#include "ui/mainwindow/MainWindow.h"

#include "commands/CommandRegistry.h"
#include "commands/ToolbarController.h"
#include "commands/WorkspaceController.h"
#include "ui/UiMetrics.h"
#include "ui/mainwindow/TitleBar.h"
#include "ui/dialogs/ShortcutSettingsDialog.h"
#include "ui/dialogs/ToolbarSettingsDialog.h"

#include <QAction>
#include <QHBoxLayout>
#include <QIcon>
#include <QMenuBar>
#include <QStyle>
#include <QToolButton>
#include <QToolBar>
#include <QtAlgorithms>

namespace miaolan {
namespace ui {

void MainWindow::registerMenuBarCorner()
{
    auto addText = [this](QAction *action) {
        if (!action) {
            return;
        }
        auto *button = new QToolButton(m_titleBar);
        button->setDefaultAction(action);
        button->setObjectName(QStringLiteral("menuBarCornerButton"));
        button->setAutoRaise(true);
        button->setToolButtonStyle(Qt::ToolButtonTextOnly);
        button->setFixedHeight(kBarHeight);
        button->setFocusPolicy(Qt::NoFocus);
        m_titleBar->addRightWidget(button);
    };
    auto addIcon = [this](const QString &iconPath, const QString &tooltip,
                          const QString &commandId) {
        auto *button = new QToolButton(m_titleBar);
        button->setObjectName(QStringLiteral("menuBarCornerButton"));
        button->setAutoRaise(true);
        button->setToolButtonStyle(Qt::ToolButtonIconOnly);
        button->setIcon(QIcon(iconPath));
        button->setIconSize(QSize(18, 18));
        button->setFixedSize(30, kBarHeight);
        button->setToolTip(tooltip);
        button->setFocusPolicy(Qt::NoFocus);
        connect(button, &QToolButton::clicked, this, [this, commandId]() {
            if (m_workspace) {
                m_workspace->executeCommand(commandId);
            }
        });
        m_titleBar->addRightWidget(button);
    };
    addText(bindCommand(QStringLiteral("app.find")));
    addText(m_dualAction);
    addText(m_hiddenAction);
    addIcon(QStringLiteral(":/icons/terminal.svg"), tr("打开终端"),
            QStringLiteral("tools.open_terminal"));
    addIcon(QStringLiteral(":/icons/view-details.svg"), tr("详细信息"),
            QStringLiteral("view.mode.details"));
    addIcon(QStringLiteral(":/icons/view-icons.svg"), tr("大图标"),
            QStringLiteral("view.mode.icons"));
    addIcon(QStringLiteral(":/icons/view-columns.svg"), tr("分栏视图"),
            QStringLiteral("view.mode.columns"));
    if (m_previewAction) {
        m_previewAction->setText(tr("预览窗口"));
        m_previewAction->setIcon(QIcon());
        addText(m_previewAction);
    }
}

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
