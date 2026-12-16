#include "ui/pane/PaneWidget.h"

#include "commands/FileActions.h"
#include "commands/MetadataController.h"
#include "commands/PaneController.h"
#include "commands/WorkspaceController.h"
#include "ui/dialogs/MetadataDialog.h"
#include "ui/fileview/FileView.h"

#include <QAction>
#include <QMenu>

namespace miaolan {
namespace ui {

void PaneWidget::syncSelectionFromController()
{
    commands::PaneController *ctrl = controller();
    if (!ctrl) {
        return;
    }
    m_syncingSelection = true;
    m_fileView->setSelectedNames(ctrl->selectedNames());
    m_syncingSelection = false;
    refreshStatus();
    schedulePreviewUpdate();
}

void PaneWidget::onViewSelectionChanged()
{
    if (m_syncingSelection) {
        return;
    }
    commands::PaneController *ctrl = controller();
    if (!ctrl) {
        return;
    }
    m_syncingSelection = true;
    ctrl->setSelectedNames(m_fileView->selectedEntryNames());
    m_syncingSelection = false;
    refreshStatus();
    schedulePreviewUpdate();
}

void PaneWidget::onContextMenuRequested(const QPoint &globalPos, int entryIndex)
{
    commands::PaneController *ctrl = controller();
    if (ctrl && ctrl->isRemoteTab()) {
        showRemoteContextMenu(globalPos, entryIndex);
        return;
    }
    QMenu menu(this);
    auto add = [this, &menu](const QString &id, const QString &text) {
        QAction *action = menu.addAction(text);
        connect(action, &QAction::triggered, this,
                [this, id]() { m_workspace->executeCommand(id); });
        return action;
    };
    if (entryIndex >= 0) {
        add(QStringLiteral("file.open"), tr("打开"));
        add(QStringLiteral("file.open_with"), tr("打开方式…"));
        add(QStringLiteral("file.view_image"), tr("查看图片…"));
        add(QStringLiteral("file.convert_images"), tr("图片格式转换…"));
        menu.addSeparator();
        add(QStringLiteral("file.cut"), tr("剪切"));
        add(QStringLiteral("file.copy"), tr("复制"));
        add(QStringLiteral("file.rename"), tr("重命名"));
        add(QStringLiteral("file.batch_rename"), tr("批量重命名…"));
        appendUploadToRemoteAction(&menu);
        add(QStringLiteral("file.extract_here"), tr("解压到此处"));
        add(QStringLiteral("file.extract_to_folder"), tr("解压到文件夹"));
        menu.addSeparator();
        add(QStringLiteral("file.trash"), tr("删除到回收站"));
        add(QStringLiteral("file.delete"), tr("永久删除"));
        menu.addSeparator();
        add(QStringLiteral("file.properties"), tr("属性"));
        QAction *metadataAction = menu.addAction(tr("标注…"));
        connect(metadataAction, &QAction::triggered, this, &PaneWidget::openMetadataDialog);
        menu.addSeparator();
    }
    add(QStringLiteral("file.paste"), tr("粘贴"));
    add(QStringLiteral("file.new_folder"), tr("新建文件夹"));
    add(QStringLiteral("file.new_file"), tr("新建文件"));
    menu.addSeparator();
    add(QStringLiteral("edit.select_all"), tr("全选"));
    add(QStringLiteral("edit.invert_selection"), tr("反选"));
    add(QStringLiteral("edit.select_pattern"), tr("按模式选择…"));
    menu.addSeparator();
    add(QStringLiteral("nav.refresh"), tr("刷新"));
    menu.exec(globalPos);
}

void PaneWidget::openMetadataDialog()
{
    if (!m_workspace || !m_workspace->metadataController()) {
        return;
    }
    commands::PaneController *ctrl = controller();
    if (!ctrl || ctrl->isRemoteTab()) {
        return;
    }
    const QStringList paths = ctrl->selectedPaths();
    if (paths.isEmpty()) {
        return;
    }
    MetadataDialog dialog(m_workspace->metadataController(), paths, this);
    dialog.exec();
}

void PaneWidget::onFilesDropped(const QStringList &paths, const QString &targetDir, bool copy)
{
    if (handleRemoteDrop(paths, targetDir)) {
        return;
    }
    if (commands::FileActions::isArchivePseudoPath(targetDir)) {
        return; // 压缩包内为只读浏览
    }
    if (m_workspace && m_workspace->fileActions()) {
        m_workspace->fileActions()->dropPaths(paths, targetDir, copy);
    }
}

} // namespace ui
} // namespace miaolan
