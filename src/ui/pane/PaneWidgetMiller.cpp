#include "ui/pane/PaneWidget.h"

#include "commands/FileActions.h"
#include "commands/PaneController.h"
#include "commands/WorkspaceController.h"
#include "ui/fileview/FileView.h"

#include <QMessageBox>

namespace miaolan {
namespace ui {

void PaneWidget::connectMillerSignals()
{
    // 分栏视图：数据由工作区命令层提供；激活交由面板按本地/压缩包规则处理。
    if (m_workspace) {
        m_fileView->setMillerEntryProvider([workspace = m_workspace](const QString &path) {
            return workspace->directoryEntries(path);
        });
    }
    connect(m_fileView, &FileView::millerFileActivated, this, [this](const QString &path) {
        commands::PaneController *pane = controller();
        if (pane && !pane->isRemoteTab()) {
            QString error;
            if (!m_workspace->fileActions()->openPath(path, &error) && !error.isEmpty()) {
                QMessageBox::warning(this, tr("打开失败"), error);
            }
        }
    });
    connect(m_fileView, &FileView::millerDirectoryActivated, this, [this](const QString &path) {
        if (commands::PaneController *pane = controller()) {
            pane->openPath(path);
        }
    });
}

} // namespace ui
} // namespace miaolan
