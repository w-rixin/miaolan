#include "ui/mainwindow/MainWindow.h"

#include "commands/FileActions.h"
#include "commands/PaneController.h"
#include "commands/WorkspaceController.h"
#include "domain/FileEntry.h"
#include "ui/dialogs/BatchRenameDialog.h"

#include <QMessageBox>
#include <QStringList>

namespace miaolan {
namespace ui {

void MainWindow::batchRenameAction()
{
    commands::PaneController *pane = activePane();
    if (!pane || !fileActions()) {
        return;
    }
    const QStringList paths = pane->selectedPaths();
    if (paths.isEmpty()) {
        QMessageBox::information(this, tr("批量重命名"), tr("请先选择要重命名的项目。"));
        return;
    }
    if (!ensureWritableLocation()) {
        return;
    }
    QStringList existingNames;
    for (const domain::FileEntry &entry : pane->entries()) {
        existingNames.append(entry.name);
    }
    BatchRenameDialog dialog(fileActions(), paths, existingNames, this);
    dialog.exec();
}

} // namespace ui
} // namespace miaolan
