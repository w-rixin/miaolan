#include "ui/pane/PaneWidget.h"

#include "commands/ExpansionController.h"
#include "commands/FileActions.h"
#include "commands/PaneController.h"
#include "commands/WorkspaceController.h"
#include "domain/TabState.h"
#include "ui/fileview/FileListModel.h"
#include "ui/fileview/FileView.h"
#include "ui/pane/PaneTabBar.h"

#include <QAction>
#include <QClipboard>
#include <QGuiApplication>
#include <QMenu>
#include <QPoint>
#include <QTabBar>

namespace miaolan {
namespace ui {

void PaneWidget::onAddressSubmitted(const QString &text)
{
    commands::PaneController *ctrl = controller();
    if (!ctrl) {
        return;
    }
    const QString trimmed = text.trimmed();
    // 地址栏以 ":" 开头视为命令 ID（与命令面板互补：面板找命令，地址栏直接执行）。
    if (trimmed.startsWith(QLatin1Char(':')) && trimmed.size() > 1) {
        const QString id = trimmed.mid(1).trimmed();
        if (m_workspace && !id.isEmpty()) {
            m_workspace->executeCommand(id);
        }
        return;
    }
    ctrl->openPath(trimmed);
}

void PaneWidget::connectExtraSignals(commands::PaneController *ctrl)
{
    if (!ctrl) {
        return;
    }
    // 标签页：拖拽排序、双击空白新建、右键菜单。
    m_tabBar->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(m_tabBar, &PaneTabBar::tabReorderRequested, this,
            [ctrl](int from, int to) { ctrl->moveTab(from, to); });
    connect(m_tabBar, &PaneTabBar::tabDroppedOutside, this,
            [this, ctrl](int index, const QPoint &globalPos) {
                if (index < 0 || index >= ctrl->state().tabs.size()) {
                    return;
                }
                emit tabDroppedToOtherPane(ctrl->state().tabs.at(index).path, globalPos);
            });
    connect(m_tabBar, &PaneTabBar::emptyDoubleClicked, this,
            [ctrl]() { ctrl->openInNewTab(ctrl->currentTab().path); });
    connect(m_tabBar, &QWidget::customContextMenuRequested, this, &PaneWidget::showTabContextMenu);

    // 鼠标侧键后退/前进。
    connect(m_fileView, &FileView::backRequested, this, [ctrl]() { ctrl->goBack(); });
    connect(m_fileView, &FileView::forwardRequested, this, [ctrl]() { ctrl->goForward(); });

    // 列表内联重命名提交 → 命令层排队执行。
    connect(m_fileView->model(), &FileListModel::renameRequested, this,
            [this](const QString &oldPath, const QString &newName) {
                if (m_workspace && m_workspace->fileActions()) {
                    m_workspace->fileActions()->renamePath(oldPath, newName);
                }
            });

    // 后台文件夹大小回填：更新列表大小列与状态行。
    connect(ctrl, &commands::PaneController::folderSizeReady, this,
            [this](const QString &name, qint64 bytes) {
                m_fileView->model()->setFolderSize(name, bytes);
                refreshStatus();
            });

    // 文件夹内联展开：点击三角切换展开，展开数据变化后重建列表。
    connect(m_fileView, &FileView::expandToggled, this, [ctrl](const QString &folderPath) {
        if (commands::ExpansionController *expansion = ctrl->expansion()) {
            expansion->toggle(folderPath);
        }
    });
    connect(ctrl, &commands::PaneController::expansionChanged, this, &PaneWidget::refreshView);
}

void PaneWidget::showTabContextMenu(const QPoint &pos)
{
    commands::PaneController *ctrl = controller();
    if (!ctrl || !m_tabBar) {
        return;
    }
    const int index = m_tabBar->tabAt(pos);
    if (index < 0 || index >= ctrl->state().tabs.size()) {
        return;
    }
    const QString path = ctrl->state().tabs.at(index).path;
    const int count = ctrl->state().tabs.size();

    QMenu menu(this);

    QAction *copyPath = menu.addAction(tr("复制标签路径"));
    connect(copyPath, &QAction::triggered, this, [path]() {
        if (QClipboard *clipboard = QGuiApplication::clipboard()) {
            clipboard->setText(path);
        }
    });

    QAction *otherPane = menu.addAction(tr("在另一栏打开"));
    otherPane->setEnabled(m_workspace && m_workspace->dualPane());
    connect(otherPane, &QAction::triggered, this, [this, path]() {
        if (!m_workspace) {
            return;
        }
        const int other = m_paneIndex == 0 ? 1 : 0;
        if (commands::PaneController *target = m_workspace->pane(other)) {
            m_workspace->setActivePane(other);
            target->openPath(path);
        }
    });

    menu.addSeparator();
    QAction *newTab = menu.addAction(tr("新建标签页"));
    connect(newTab, &QAction::triggered, this,
            [ctrl]() { ctrl->openInNewTab(ctrl->currentTab().path); });

    QAction *closeThis = menu.addAction(tr("关闭此标签"));
    closeThis->setEnabled(count > 1);
    connect(closeThis, &QAction::triggered, this,
            [ctrl, index]() { ctrl->closeTab(index); });

    QAction *closeOthers = menu.addAction(tr("关闭其他标签"));
    closeOthers->setEnabled(count > 1);
    connect(closeOthers, &QAction::triggered, this,
            [ctrl, index]() { ctrl->closeOtherTabs(index); });

    QAction *closeRight = menu.addAction(tr("关闭右侧标签"));
    closeRight->setEnabled(index < count - 1);
    connect(closeRight, &QAction::triggered, this,
            [ctrl, index]() { ctrl->closeTabsRightOf(index); });

    menu.exec(m_tabBar->mapToGlobal(pos));
}

} // namespace ui
} // namespace miaolan
