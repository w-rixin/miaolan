#include "ui/mainwindow/MainWindow.h"

#include "commands/FileActions.h"
#include "commands/PaneController.h"
#include "commands/WorkspaceController.h"
#include "domain/RemoteModels.h"

#include <QMessageBox>

namespace miaolan {
namespace ui {

void MainWindow::openTerminalAt(const QString &directory)
{
    if (!fileActions()) {
        return;
    }
    QString target = directory;
    if (target.isEmpty()) {
        if (commands::PaneController *pane = activePane()) {
            target = pane->currentTab().path;
        }
    }
    if (target.isEmpty() || domain::isRemoteTabPath(target)) {
        QMessageBox::information(this, tr("打开终端"), tr("当前面板没有可用的本地目录。"));
        return;
    }
    if (commands::FileActions::isArchivePseudoPath(target)) {
        target = commands::FileActions::archiveParentDir(target);
    }
    if (target.isEmpty() || domain::isRemoteTabPath(target)) {
        QMessageBox::information(this, tr("打开终端"), tr("当前面板没有可用的本地目录。"));
        return;
    }
    QString error;
    if (!commands::FileActions::openTerminal(target, &error) && !error.isEmpty()) {
        QMessageBox::warning(this, tr("打开终端"), error);
    }
}

void MainWindow::openTerminalAction()
{
    if (commands::PaneController *pane = activePane()) {
        openTerminalAt(pane->currentTab().path);
    }
}

} // namespace ui
} // namespace miaolan
