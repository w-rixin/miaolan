#include "ui/mainwindow/MainWindow.h"

#include "commands/FileActions.h"
#include "commands/PaneController.h"
#include "commands/WorkspaceController.h"

#include <QMessageBox>
#include <QString>

namespace miaolan {
namespace ui {

void MainWindow::openFromSearch(const QString &absPath)
{
    if (absPath.isEmpty() || !fileActions()) {
        return;
    }
    QString error;
    if (!fileActions()->openPath(absPath, &error) && !error.isEmpty()) {
        QMessageBox::warning(this, tr("打开失败"), error);
    }
}

void MainWindow::revealFromSearch(const QString &absPath)
{
    commands::PaneController *pane = activePane();
    if (!pane) {
        return;
    }
    leaveSearchPage();
    if (!pane->revealPath(absPath)) {
        QMessageBox::information(this, tr("打开所在位置"),
                                 tr("无法定位到：%1").arg(absPath));
    }
}

} // namespace ui
} // namespace miaolan
