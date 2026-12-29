#include "ui/pane/PaneWidget.h"

#include "commands/CommandRegistry.h"
#include "commands/ContextMenuController.h"
#include "commands/FileActions.h"
#include "commands/MetadataController.h"
#include "commands/PaneController.h"
#include "commands/WorkspaceController.h"
#include "domain/FileEntry.h"
#include "ui/MenuIcons.h"
#include "ui/dialogs/MetadataDialog.h"
#include "ui/fileview/FileView.h"

#include <QAction>
#include <QIcon>
#include <QMenu>
#include <QMessageBox>
#include <QSet>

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
    if (ctrl && commands::FileActions::isArchivePseudoPath(ctrl->currentTab().path)) {
        showArchiveContextMenu(globalPos, entryIndex);
        return;
    }
    // 右键某面板时先激活它，确保「全选/占位命令」等作用于该面板。
    if (m_workspace) {
        m_workspace->setActivePane(m_paneIndex);
    }
    auto openTerminalAt = [this](const QString &directory) {
        if (!m_workspace || !m_workspace->fileActions()) {
            return;
        }
        QString error;
        if (!commands::FileActions::openTerminal(directory, &error) && !error.isEmpty()) {
            QMessageBox::warning(this, tr("打开终端"), error);
        }
    };
    QMenu menu(this);
    auto add = [this, &menu](const QString &id, const QString &text) {
        QAction *action = menu.addAction(text);
        action->setIcon(MenuIcons::forCommand(id));
        connect(action, &QAction::triggered, this,
                [this, id]() { m_workspace->executeCommand(id); });
        return action;
    };
    auto addTo = [this](QMenu *target, const QString &id, const QString &text) {
        QAction *action = target->addAction(text);
        action->setIcon(MenuIcons::forCommand(id));
        connect(action, &QAction::triggered, this,
                [this, id]() { m_workspace->executeCommand(id); });
        return action;
    };

    if (entryIndex >= 0) {
        // 选中对象菜单：只包含对选中项目本身的操作。
        const QStringList selected = ctrl ? ctrl->selectedPaths() : QStringList();
        add(QStringLiteral("file.open"), tr("打开"));
        add(QStringLiteral("file.edit_text"), tr("编辑"));
        QMenu *openWith = menu.addMenu(tr("打开方式"));
        bool listed = false;
        if (selected.size() == 1 && m_workspace && m_workspace->fileActions()) {
            const QList<commands::FileActions::AppChoice> apps =
                m_workspace->fileActions()->applicationsFor(selected.first());
            int shown = 0;
            for (const commands::FileActions::AppChoice &app : apps) {
                if (app.note.isEmpty() || shown >= 6) {
                    continue;
                }
                QAction *action =
                    openWith->addAction(QStringLiteral("%1  (%2)").arg(app.name, app.note));
                const QString path = selected.first();
                const QString exec = app.exec;
                connect(action, &QAction::triggered, this, [this, path, exec]() {
                    QString error;
                    if (!m_workspace->fileActions()->openWith(path, exec, &error)
                        && !error.isEmpty()) {
                        QMessageBox::warning(this, tr("打开失败"), error);
                    }
                });
                ++shown;
                listed = true;
            }
        }
        if (listed) {
            openWith->addSeparator();
        }
        addTo(openWith, QStringLiteral("file.open_with"), tr("其他应用…"));
        // 自定义附加命令（默认含「通过廉勤通发送」）：由 ContextMenuController 驱动，
        // 避免硬编码，用户可在设置中增删；统一走命令总线由 activePane 选中项执行。
        if (m_workspace && m_workspace->contextMenuController()) {
            const QStringList extra = m_workspace->contextMenuController()->items();
            if (!extra.isEmpty()) {
                menu.addSeparator();
            }
            for (const QString &id : extra) {
                QString title = id;
                if (m_workspace->registry()) {
                    const QString registered = m_workspace->registry()->title(id);
                    if (!registered.isEmpty()) {
                        title = registered;
                    }
                }
                QAction *extraAction = menu.addAction(MenuIcons::forCommand(id), title);
                connect(extraAction, &QAction::triggered, this,
                        [this, id]() { m_workspace->executeCommand(id); });
            }
        }
        menu.addSeparator();
        add(QStringLiteral("file.cut"), tr("剪切"));
        add(QStringLiteral("file.copy"), tr("复制"));
        QMenu *copyAs = menu.addMenu(tr("复制为"));
        addTo(copyAs, QStringLiteral("edit.copy_path"), tr("完整路径"));
        addTo(copyAs, QStringLiteral("edit.copy_name"), tr("文件名"));
        addTo(copyAs, QStringLiteral("edit.copy_base_name"), tr("名称（不含扩展名）"));
        addTo(copyAs, QStringLiteral("edit.copy_dir_path"), tr("所在文件夹路径"));
        add(QStringLiteral("file.rename"), tr("重命名"));
        add(QStringLiteral("edit.select_same_type"), tr("选择同类项"));

        bool onlyDirs = ctrl && !selected.isEmpty();
        if (onlyDirs) {
            QSet<QString> selectedNames;
            for (const QString &name : ctrl->selectedNames()) {
                selectedNames.insert(name);
            }
            const QList<domain::FileEntry> &entries = ctrl->entries();
            for (const domain::FileEntry &entry : entries) {
                if (selectedNames.contains(entry.name) && !entry.isDir) {
                    onlyDirs = false;
                    break;
                }
            }
        }
        // 3.4.5：右键单个文件夹可直接收藏/取消收藏（与地址栏星标同步）。
        if (onlyDirs && selected.size() == 1 && m_workspace) {
            const QString folder = selected.first();
            const bool starred = m_workspace->isFavorite(folder);
            QAction *favAction = menu.addAction(
                MenuIcons::forCommand(QStringLiteral("nav.favorite")),
                starred ? tr("取消收藏此文件夹") : tr("收藏此文件夹"));
            connect(favAction, &QAction::triggered, this,
                    [this, folder]() { m_workspace->toggleFavorite(folder); });
            menu.addSeparator();
        }
        const QString terminalDir = onlyDirs ? selected.first()
                                             : (ctrl ? ctrl->currentTab().path : QString());
        QAction *terminalAction =
            menu.addAction(MenuIcons::forCommand(QStringLiteral("tools.open_terminal")),
                           onlyDirs ? tr("在终端中打开") : tr("在所在文件夹打开终端"));
        connect(terminalAction, &QAction::triggered, this,
                [openTerminalAt, terminalDir]() { openTerminalAt(terminalDir); });
        menu.addSeparator();
        bool hasArchive = false;
        for (const QString &item : selected) {
            if (commands::FileActions::isArchiveFilePath(item)) {
                hasArchive = true;
                break;
            }
        }
        if (hasArchive) {
            add(QStringLiteral("file.extract_here"), tr("解压到此处"));
            add(QStringLiteral("file.extract_to_folder"), tr("解压到文件夹"));
        }
        QMenu *compress = menu.addMenu(tr("压缩"));
        addTo(compress, QStringLiteral("file.compress"), tr("压缩…"));
        compress->addSeparator();
        addTo(compress, QStringLiteral("file.compress_zip"), tr("压缩为 ZIP (.zip)"));
        addTo(compress, QStringLiteral("file.compress_targz"), tr("压缩为 tar.gz (.tar.gz)"));
        add(QStringLiteral("file.burn"), tr("刻录 / 制作镜像…"));
        menu.addSeparator();
        add(QStringLiteral("file.trash"), tr("删除到回收站"));
        add(QStringLiteral("file.delete"), tr("永久删除"));
        menu.addSeparator();
        add(QStringLiteral("file.properties"), tr("属性"));
        QAction *checksumItem = add(QStringLiteral("file.checksum"), tr("文件摘要（校验和）…"));
        if (selected.size() != 1
            || (m_workspace && m_workspace->fileActions()
                && m_workspace->fileActions()->inspect(selected.first()).isDir)) {
            checksumItem->setEnabled(false);
        }
        QAction *metadataAction = menu.addAction(
            MenuIcons::forCommand(QStringLiteral("file.properties")), tr("标注与外观…"));
        connect(metadataAction, &QAction::triggered, this, &PaneWidget::openMetadataDialog);
    } else {
        // 空白区域菜单：新建、粘贴、撤销与选择类操作。
        QMenu *newMenu = menu.addMenu(tr("新建"));
        addTo(newMenu, QStringLiteral("file.new_folder"), tr("新建文件夹"));
        newMenu->addSeparator();
        addTo(newMenu, QStringLiteral("file.new_text"), tr("文本文档 (.txt)"));
        addTo(newMenu, QStringLiteral("file.new_markdown"), tr("Markdown 文档 (.md)"));
        addTo(newMenu, QStringLiteral("file.new_docx"), tr("Word 文档 (.docx)"));
        addTo(newMenu, QStringLiteral("file.new_xlsx"), tr("Excel 表格 (.xlsx)"));
        addTo(newMenu, QStringLiteral("file.new_pptx"), tr("PowerPoint 演示文稿 (.pptx)"));
        add(QStringLiteral("file.paste"), tr("粘贴"));
        QAction *undoAction = add(QStringLiteral("file.undo"), tr("撤销"));
        undoAction->setEnabled(m_workspace && m_workspace->fileActions()
                               && m_workspace->fileActions()->canUndo());
        menu.addSeparator();
        add(QStringLiteral("edit.select_all"), tr("全选"));
        add(QStringLiteral("edit.invert_selection"), tr("反选"));
        add(QStringLiteral("tools.open_terminal"), tr("在此打开终端"));
        add(QStringLiteral("nav.refresh"), tr("刷新"));
    }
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
        // 拖入压缩包内：从本地文件/目录导入并重打包（仅接受本地路径）。
        QStringList localPaths;
        for (const QString &path : paths) {
            if (!commands::FileActions::isArchivePseudoPath(path)) {
                localPaths.append(path);
            }
        }
        if (m_workspace && m_workspace->fileActions() && !localPaths.isEmpty()) {
            m_workspace->fileActions()->archiveImport(localPaths, targetDir);
        }
        return;
    }
    if (m_workspace && m_workspace->fileActions()) {
        m_workspace->fileActions()->dropPaths(paths, targetDir, copy);
    }
}

} // namespace ui
} // namespace miaolan
