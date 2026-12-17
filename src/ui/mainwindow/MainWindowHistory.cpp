#include "ui/mainwindow/MainWindow.h"

#include "commands/FileActions.h"
#include "ui/dialogs/OperationHistoryDialog.h"

namespace miaolan {
namespace ui {

void MainWindow::openOperationHistoryDialog()
{
    commands::FileActions *actions = fileActions();
    if (!actions) {
        return;
    }
    if (!m_operationHistoryDialog) {
        auto *dialog = new OperationHistoryDialog(actions, this);
        dialog->setAttribute(Qt::WA_DeleteOnClose, true);
        m_operationHistoryDialog = dialog;
    }
    m_operationHistoryDialog->show();
    m_operationHistoryDialog->raise();
    m_operationHistoryDialog->activateWindow();
}

} // namespace ui
} // namespace miaolan
