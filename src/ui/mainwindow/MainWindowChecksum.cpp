#include "ui/mainwindow/MainWindow.h"

#include "commands/PaneController.h"
#include "ui/dialogs/ChecksumDialog.h"

#include <QMessageBox>

namespace miaolan {
namespace ui {

void MainWindow::checksumAction()
{
    commands::PaneController *pane = activePane();
    if (!pane || pane->isRemoteTab()) {
        QMessageBox::information(this, tr("文件摘要"),
                                 tr("远程文件请先下载到本地后再计算摘要。"));
        return;
    }
    const QStringList paths = selectedPathsOrWarn();
    if (paths.isEmpty()) {
        return;
    }
    if (paths.size() > 1) {
        QMessageBox::information(this, tr("文件摘要"), tr("请一次选择一个文件计算摘要。"));
        return;
    }
    ChecksumDialog dialog(paths.first(), this);
    dialog.exec();
}

} // namespace ui
} // namespace miaolan
