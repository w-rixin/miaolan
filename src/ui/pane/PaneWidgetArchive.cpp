#include "ui/pane/PaneWidget.h"

#include "commands/FileActions.h"
#include "commands/PaneController.h"
#include "commands/WorkspaceController.h"
#include "ui/MenuIcons.h"

#include <QAction>
#include <QMenu>

namespace miaolan {
namespace ui {

void PaneWidget::showArchiveContextMenu(const QPoint &globalPos, int entryIndex)
{
    commands::PaneController *ctrl = controller();
    if (!ctrl || !m_workspace) {
        return;
    }
    m_workspace->setActivePane(m_paneIndex);
    QMenu menu(this);
    menu.setStyleSheet(QStringLiteral(
        "QMenu { padding: 2px; } QMenu::item { padding: 3px 20px 3px 8px; }"));
    auto add = [this, &menu](const QString &id, const QString &text) -> QAction * {
        QAction *action = menu.addAction(text);
        action->setIcon(MenuIcons::forCommand(id));
        connect(action, &QAction::triggered, this,
                [this, id]() { m_workspace->executeCommand(id); });
        return action;
    };

    if (entryIndex >= 0) {
        add(QStringLiteral("file.open"), tr("查看"));
        menu.addSeparator();
        QAction *renameAction = add(QStringLiteral("file.rename"), tr("重命名"));
        QAction *deleteAction = add(QStringLiteral("file.delete"), tr("从压缩包删除"));
        if (ctrl->selectedNames().isEmpty()) {
            renameAction->setEnabled(false);
            deleteAction->setEnabled(false);
        }
        menu.addSeparator();
        add(QStringLiteral("edit.copy_path"), tr("复制包内完整路径"));
        add(QStringLiteral("edit.copy_name"), tr("复制文件名"));
    } else {
        add(QStringLiteral("file.new_folder"), tr("新建文件夹"));
        add(QStringLiteral("file.new_text"), tr("新建文本文档"));
        menu.addSeparator();
        add(QStringLiteral("file.archive_import"), tr("导入文件到压缩包…"));
        add(QStringLiteral("file.paste"), tr("从剪贴板导入"));
        menu.addSeparator();
        add(QStringLiteral("edit.select_all"), tr("全选"));
        add(QStringLiteral("nav.refresh"), tr("刷新"));
    }
    menu.exec(globalPos);
}

} // namespace ui
} // namespace miaolan
