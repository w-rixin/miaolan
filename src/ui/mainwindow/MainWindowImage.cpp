#include "ui/mainwindow/MainWindow.h"

#include "commands/PaneController.h"
#include "commands/WorkspaceController.h"
#include "domain/FileEntry.h"
#include "domain/FileTypes.h"
#include "infra/PathUtils.h"
#include "ui/dialogs/ImageViewerDialog.h"

#include <QMessageBox>
#include <QStringList>

namespace miaolan {
namespace ui {

void MainWindow::viewImagesAction()
{
    commands::PaneController *pane = activePane();
    if (!pane) {
        return;
    }
    const QStringList selected = pane->selectedPaths();
    if (selected.isEmpty()) {
        QMessageBox::information(this, tr("查看图片"), tr("请先选择要查看的图片。"));
        return;
    }
    QStringList images;
    for (const QString &item : selected) {
        domain::FileEntry entry;
        entry.name = path::displayName(item);
        if (domain::kindOf(entry) == domain::FileKind::Image) {
            images.append(item);
        }
    }
    if (images.isEmpty()) {
        QMessageBox::information(this, tr("查看图片"), tr("选中的项目中没有图片。"));
        return;
    }
    ImageViewerDialog dialog(images, 0, this);
    dialog.exec();
}

} // namespace ui
} // namespace miaolan
