#include "ui/mainwindow/MainWindow.h"

#include "commands/CommandRegistry.h"
#include "commands/ToolbarController.h"
#include "ui/UiMetrics.h"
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
    auto *corner = new QWidget(menuBar());
    corner->setObjectName(QStringLiteral("menuBarCorner"));
    auto *layout = new QHBoxLayout(corner);
    layout->setContentsMargins(0, 0, 4, 0);
    layout->setSpacing(2);
    auto addButton = [corner, layout](QAction *action) {
        auto *button = new QToolButton(corner);
        button->setDefaultAction(action);
        button->setObjectName(QStringLiteral("menuBarCornerButton"));
        button->setAutoRaise(true);
        button->setToolButtonStyle(Qt::ToolButtonTextOnly);
        button->setFixedHeight(kBarHeight);
        button->setFocusPolicy(Qt::NoFocus);
        layout->addWidget(button);
    };
    addButton(bindCommand(QStringLiteral("app.find")));
    addButton(m_dualAction);
    addButton(m_treeAction);
    addButton(m_hiddenAction);
    if (m_previewAction) {
        auto *previewButton = new QToolButton(corner);
        QIcon icon = QIcon::fromTheme(QStringLiteral("document-preview"));
        if (icon.isNull()) {
            icon = style()->standardIcon(QStyle::SP_FileDialogContentsView);
        }
        m_previewAction->setIcon(icon);
        previewButton->setDefaultAction(m_previewAction);
        previewButton->setObjectName(QStringLiteral("menuBarCornerButton"));
        previewButton->setAutoRaise(true);
        previewButton->setToolButtonStyle(Qt::ToolButtonIconOnly);
        previewButton->setFixedHeight(kBarHeight);
        previewButton->setFocusPolicy(Qt::NoFocus);
        layout->addWidget(previewButton);
    }
    menuBar()->setCornerWidget(corner, Qt::TopRightCorner);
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
