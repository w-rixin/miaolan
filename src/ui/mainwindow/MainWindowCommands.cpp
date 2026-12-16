#include "ui/mainwindow/MainWindow.h"

#include "commands/CommandRegistry.h"
#include "commands/PaneController.h"
#include "commands/ToolbarController.h"
#include "commands/WorkspaceController.h"
#include "ui/pane/PaneWidget.h"
#include "ui/quicksearch/QuickSearchPanel.h"
#include "ui/sidebar/SidebarWidget.h"
#include "ui/tree/FolderTreeWidget.h"

#include <QAction>
#include <QApplication>
#include <QCloseEvent>
#include <QCoreApplication>
#include <QKeySequence>
#include <QLabel>
#include <QMessageBox>
#include <QShortcut>
#include <QSignalBlocker>
#include <QSplitter>
#include <QStackedWidget>

namespace miaolan {
namespace ui {

QAction *MainWindow::bindCommand(const QString &id)
{
    if (QAction *existing = m_commandActions.value(id)) {
        return existing;
    }
    auto *action = new QAction(m_commands->title(id), this);
    action->setShortcut(m_commands->shortcut(id));
    action->setToolTip(m_commands->title(id));
    connect(action, &QAction::triggered, this, [this, id]() { m_commands->execute(id); });
    m_commandActions.insert(id, action);
    return action;
}

QAction *MainWindow::bindCheckableCommand(const QString &id)
{
    QAction *action = bindCommand(id);
    action->setCheckable(true);
    return action;
}

void MainWindow::connectSignals()
{
    connect(m_workspace, &commands::WorkspaceController::activePaneChanged, this,
            &MainWindow::onActivePaneChanged);
    connect(m_workspace, &commands::WorkspaceController::dualPaneChanged, this,
            [this](bool dual) {
                if (m_rightPane) {
                    m_rightPane->setVisible(dual);
                }
                syncCommandStates();
            });
    connect(m_workspace, &commands::WorkspaceController::layoutChanged, this,
            &MainWindow::syncCommandStates);
    connect(m_workspace, &commands::WorkspaceController::previewVisibleChanged, this,
            [this](bool) { syncCommandStates(); });
    connect(m_workspace, &commands::WorkspaceController::layoutApplied, this,
            &MainWindow::onLayoutApplied);
    connect(m_workspace, &commands::WorkspaceController::placesChanged, this, [this]() {
        if (m_sidebar) {
            m_sidebar->setPlaces(m_workspace->places());
        }
    });
    connect(qApp, &QApplication::focusChanged, this, &MainWindow::onFocusChanged);
    connect(m_commands, &commands::CommandRegistry::shortcutsChanged, this,
            [this](const QString &id) {
                if (QAction *action = m_commandActions.value(id)) {
                    action->setShortcut(m_commands->shortcut(id));
                }
            });
    if (m_toolbarCustom) {
        connect(m_toolbarCustom, &commands::ToolbarController::toolbarChanged, this,
                &MainWindow::rebuildToolBar);
    }

    if (m_paneSplitter) {
        connect(m_paneSplitter, &QSplitter::splitterMoved, this, [this](int, int) {
            m_workspace->setSplitterSizes(m_paneSplitter->sizes());
        });
    }
    if (m_sidebar) {
        connect(m_sidebar, &SidebarWidget::placeActivated, this, [this](const QString &path) {
            if (commands::PaneController *pane =
                    m_workspace->pane(m_workspace->activePane())) {
                pane->openPath(path);
            }
        });
        connect(m_sidebar, &SidebarWidget::removeFavoriteRequested, this,
                [this](const QString &path) { m_workspace->toggleFavorite(path); });
    }
    if (m_sharedTree) {
        connect(m_sharedTree, &FolderTreeWidget::pathActivated, this, [this](const QString &path) {
            if (commands::PaneController *pane =
                    m_workspace->pane(m_workspace->activePane())) {
                if (!pane->isRemoteTab()) {
                    pane->openPath(path);
                }
            }
        });
        connect(m_workspace, &commands::WorkspaceController::activePaneChanged, this,
                [this](int) { syncSharedTree(); });
        connect(m_workspace, &commands::WorkspaceController::layoutChanged, this,
                &MainWindow::syncSharedTree);
        for (int index = 0; index < 2; ++index) {
            if (commands::PaneController *pane = m_workspace->pane(index)) {
                connect(pane, &commands::PaneController::viewStateChanged, this,
                        &MainWindow::syncSharedTree);
                connect(pane, &commands::PaneController::currentTabChanged, this,
                        &MainWindow::syncSharedTree);
            }
        }
    }
    if (m_searchPage) {
        connect(m_searchPage, &QuickSearchPanel::backRequested, this,
                &MainWindow::leaveSearchPage);
        connect(m_searchPage, &QuickSearchPanel::openRequested, this,
                &MainWindow::openFromSearch);
        connect(m_searchPage, &QuickSearchPanel::revealRequested, this,
                &MainWindow::revealFromSearch);
    }

    m_searchEscape = new QShortcut(QKeySequence(Qt::Key_Escape), this);
    m_searchEscape->setEnabled(false);
    connect(m_searchEscape, &QShortcut::activated, this, &MainWindow::leaveSearchPage);
}

void MainWindow::syncCommandStates()
{
    if (!m_workspace || !m_dualAction || !m_treeAction || !m_hiddenAction) {
        return;
    }
    commands::PaneController *active = m_workspace->pane(m_workspace->activePane());
    if (!active) {
        return;
    }
    const QSignalBlocker blockDual(m_dualAction);
    const QSignalBlocker blockTree(m_treeAction);
    const QSignalBlocker blockHidden(m_hiddenAction);
    m_dualAction->setChecked(m_workspace->dualPane());
    m_treeAction->setChecked(active->state().treeVisible);
    m_hiddenAction->setChecked(active->currentTab().showHidden);
    if (m_previewAction) {
        QSignalBlocker blockPreview(m_previewAction);
        m_previewAction->setChecked(m_workspace->previewVisible());
    }
}

void MainWindow::onActivePaneChanged(int index)
{
    if (m_leftPane) {
        m_leftPane->setActive(index == 0);
    }
    if (m_rightPane) {
        m_rightPane->setActive(index == 1);
    }
    syncCommandStates();
}

void MainWindow::onFocusChanged(QWidget *oldWidget, QWidget *nowWidget)
{
    Q_UNUSED(oldWidget);
    if (!nowWidget || !m_workspace) {
        return;
    }
    if (m_leftPane && m_leftPane->isAncestorOf(nowWidget)) {
        m_workspace->setActivePane(0);
    } else if (m_rightPane && m_rightPane->isAncestorOf(nowWidget)) {
        m_workspace->setActivePane(1);
    }
}

void MainWindow::enterSearchPage()
{
    if (!m_stack || !m_searchPage) {
        return;
    }
    const bool alreadyOnSearch = m_stack->currentWidget() == m_searchPage;
    // 普通进入检索页时清除上次的目录范围；「在当前文件夹中搜索」会随后重新设置范围。
    m_searchPage->setScopePrefix(QString());
    if (alreadyOnSearch) {
        return;
    }
    m_stack->setCurrentWidget(m_searchPage);
    if (m_searchEscape) {
        m_searchEscape->setEnabled(true);
    }
    if (m_statusLabel) {
        m_statusLabel->setText(tr("快速检索"));
    }
}

void MainWindow::leaveSearchPage()
{
    if (!m_stack || !m_browsePage || m_stack->currentWidget() == m_browsePage) {
        return;
    }
    m_stack->setCurrentWidget(m_browsePage);
    if (m_searchEscape) {
        m_searchEscape->setEnabled(false);
    }
    if (m_statusLabel) {
        m_statusLabel->setText(tr("就绪"));
    }
}

void MainWindow::restoreWindowState(const QByteArray &geometry)
{
    if (!geometry.isEmpty()) {
        restoreGeometry(geometry);
    }
}

void MainWindow::openLocations(const QStringList &paths)
{
    if (m_workspace) {
        m_workspace->openLocations(paths);
    }
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    emit windowStateChanged(saveGeometry());
    QMainWindow::closeEvent(event);
}

void MainWindow::showAbout()
{
    QMessageBox::about(
        this, tr("关于秒览"),
        tr("<b>秒览</b> %1<br>银河麒麟双栏文件管理器。<br>出品人：日新月异")
            .arg(QCoreApplication::applicationVersion()));
}

} // namespace ui
} // namespace miaolan
