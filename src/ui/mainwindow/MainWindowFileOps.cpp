#include "ui/mainwindow/MainWindow.h"

#include "commands/FileActions.h"
#include "commands/PaneController.h"
#include "infra/PathUtils.h"
#include "ui/pane/PaneWidget.h"

#include <QInputDialog>
#include <QLineEdit>
#include <QMessageBox>
#include <QStringList>

namespace miaolan {
namespace ui {

void MainWindow::copySelectionAction()
{
    const QStringList paths = selectedPathsOrWarn();
    if (paths.isEmpty() || !fileActions() || !ensureWritableLocation()) {
        return;
    }
    fileActions()->copyPaths(paths);
}

void MainWindow::cutSelectionAction()
{
    const QStringList paths = selectedPathsOrWarn();
    if (paths.isEmpty() || !fileActions() || !ensureWritableLocation()) {
        return;
    }
    fileActions()->cutPaths(paths);
}

void MainWindow::pasteSelectionAction()
{
    if (tryArchivePaste()) {
        return;
    }
    commands::PaneController *pane = activePane();
    if (pane && pane->isRemoteTab()) {
        if (PaneWidget *widget = activePaneWidget()) {
            widget->pasteIntoRemote();
        }
        return;
    }
    if (pane && fileActions() && ensureWritableLocation()) {
        fileActions()->pasteInto(pane->currentTab().path);
    }
}

void MainWindow::renameSelectionAction()
{
    // 压缩包内为事务式重建，需走专门的重命名入口（内联编辑只适用于普通目录）。
    commands::PaneController *pane = activePane();
    if (pane && !pane->isRemoteTab()
        && commands::FileActions::isArchivePseudoPath(pane->currentTab().path)) {
        tryArchiveRename();
        return;
    }
    if (pane && pane->isRemoteTab()) {
        if (PaneWidget *widget = activePaneWidget()) {
            widget->renameRemoteSelection();
        }
        return;
    }
    // 本地单选时优先进入列表内联重命名；多选或其它情形回退到输入对话框。
    if (PaneWidget *widget = activePaneWidget()) {
        if (widget->beginInlineRename()) {
            return;
        }
    }
    const QStringList paths = selectedPathsOrWarn();
    if (paths.isEmpty() || !fileActions() || !ensureWritableLocation()) {
        return;
    }
    if (paths.size() != 1) {
        QMessageBox::information(this, tr("重命名"), tr("一次只能重命名一个项目。"));
        return;
    }
    const QString oldName = path::displayName(paths.first());
    bool accepted = false;
    const QString newName = QInputDialog::getText(this, tr("重命名"), tr("新名称："),
                                                  QLineEdit::Normal, oldName, &accepted);
    if (!accepted) {
        return;
    }
    const QString cleaned = newName.trimmed();
    if (cleaned.isEmpty() || cleaned == oldName) {
        return;
    }
    fileActions()->renamePath(paths.first(), cleaned);
}

void MainWindow::trashSelectionAction()
{
    if (tryArchiveDelete(false)) {
        return;
    }
    commands::PaneController *pane = activePane();
    if (pane && pane->isRemoteTab()) {
        if (PaneWidget *widget = activePaneWidget()) {
            widget->deleteRemoteSelection();
        }
        return;
    }
    const QStringList paths = selectedPathsOrWarn();
    if (paths.isEmpty() || !fileActions() || !ensureWritableLocation()) {
        return;
    }
    fileActions()->trashPaths(paths);
}

void MainWindow::deleteSelectionAction()
{
    if (tryArchiveDelete(true)) {
        return;
    }
    commands::PaneController *pane = activePane();
    if (pane && pane->isRemoteTab()) {
        if (PaneWidget *widget = activePaneWidget()) {
            widget->deleteRemoteSelection();
        }
        return;
    }
    const QStringList paths = selectedPathsOrWarn();
    if (paths.isEmpty() || !fileActions() || !ensureWritableLocation()) {
        return;
    }
    const QMessageBox::StandardButton answer = QMessageBox::warning(
        this, tr("永久删除"),
        tr("确定永久删除选中的 %1 个项目吗？\n此操作无法撤销。").arg(paths.size()),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (answer == QMessageBox::Yes) {
        fileActions()->deletePaths(paths);
    }
}

} // namespace ui
} // namespace miaolan
