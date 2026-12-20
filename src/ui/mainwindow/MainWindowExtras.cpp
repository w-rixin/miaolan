#include "ui/mainwindow/MainWindow.h"

#include "commands/AppearanceController.h"
#include "commands/CommandRegistry.h"
#include "commands/DiffController.h"
#include "commands/PaneController.h"
#include "commands/TrashController.h"
#include "commands/WorkspaceController.h"
#include "commands/TextEditController.h"
#include "domain/TabState.h"
#include "infra/PathUtils.h"
#include "ui/dialogs/ColumnSettingsDialog.h"
#include "ui/dialogs/CommandPaletteDialog.h"
#include "ui/dialogs/ContextMenuDialog.h"
#include "ui/dialogs/DiffDialog.h"
#include "ui/dialogs/MetadataFilterDialog.h"
#include "ui/dialogs/TextEditorDialog.h"
#include "ui/dialogs/TrashDialog.h"
#include "ui/pane/PaneWidget.h"

#include <QAction>
#include <QFileDialog>
#include <QKeySequence>
#include <QMenu>
#include <QMessageBox>
#include <QPoint>
#include <QStringList>
#include <QWidget>

namespace miaolan {
namespace ui {

void MainWindow::registerExtraCommands()
{
    m_trash = new commands::TrashController(this);
    m_diff = new commands::DiffController(this);

    m_commands->registerCommand(QStringLiteral("app.command_palette"), tr("命令面板"),
                                [this]() { openCommandPalette(); },
                                QKeySequence(QStringLiteral("Ctrl+Shift+P")));
    m_commands->registerCommand(QStringLiteral("app.trash_manager"), tr("回收站…"),
                                [this]() { openTrashDialog(); });
    m_commands->registerCommand(QStringLiteral("tools.compare_files"), tr("文件对比…"),
                                [this]() { openDiffDialog(); });
    m_commands->registerCommand(QStringLiteral("file.edit_text"), tr("编辑"),
                                [this]() { editTextAction(); },
                                QKeySequence(QStringLiteral("F4")));
    m_commands->registerCommand(QStringLiteral("view.column_settings"), tr("列设置…"),
                                [this]() { openColumnSettings(); });
    m_commands->registerCommand(QStringLiteral("view.metadata_filter"), tr("标注筛选…"),
                                [this]() { openMetadataFilter(); });
    m_commands->registerCommand(QStringLiteral("tools.context_menu_settings"),
                                tr("自定义右键菜单…"),
                                [this]() { openContextMenuDialog(); });
    auto setIconPreset = [this](int side) {
        if (m_appearance) {
            m_appearance->setIconSide(side);
        }
    };
    m_commands->registerCommand(QStringLiteral("view.icon_size.small"), tr("图标·迷你"),
                                [setIconPreset]() { setIconPreset(32); });
    m_commands->registerCommand(QStringLiteral("view.icon_size.normal"), tr("图标·标准"),
                                [setIconPreset]() { setIconPreset(48); });
    m_commands->registerCommand(QStringLiteral("view.icon_size.large"), tr("图标·大"),
                                [setIconPreset]() { setIconPreset(72); });
    auto stepFont = [this](int delta) {
        if (!m_appearance) {
            return;
        }
        const int current = m_appearance->uiFontPointSize();
        const int base = current > 0 ? current : 9;
        m_appearance->setUiFontPointSize(base + delta);
    };
    m_commands->registerCommand(QStringLiteral("view.font.larger"), tr("字体·放大"),
                                [stepFont]() { stepFont(1); });
    m_commands->registerCommand(QStringLiteral("view.font.smaller"), tr("字体·缩小"),
                                [stepFont]() { stepFont(-1); });
    m_commands->registerCommand(QStringLiteral("view.font.reset"), tr("字体·跟随系统"),
                                [this]() {
                                    if (m_appearance) {
                                        m_appearance->setUiFontPointSize(0);
                                    }
                                });
}

void MainWindow::addExtraToolActions()
{
    if (!m_toolsMenu) {
        return;
    }
    m_toolsMenu->addSeparator();
    m_toolsMenu->addAction(bindCommand(QStringLiteral("app.trash_manager")));
    m_toolsMenu->addAction(bindCommand(QStringLiteral("tools.compare_files")));
    m_toolsMenu->addAction(bindCommand(QStringLiteral("view.column_settings")));
    m_toolsMenu->addAction(bindCommand(QStringLiteral("view.metadata_filter")));
    m_toolsMenu->addAction(bindCommand(QStringLiteral("tools.context_menu_settings")));
    m_toolsMenu->addAction(bindCommand(QStringLiteral("view.swap_panes")));
}

void MainWindow::onTabDroppedToOtherPane(const QString &path, const QPoint &globalPos)
{
    if (path.isEmpty() || !m_workspace) {
        return;
    }
    // 判断释放点落在哪一栏，就在那一栏的新标签中打开被拖的路径。
    const bool inLeft = m_leftPane && m_leftPane->isVisible()
                        && m_leftPane->rect().contains(m_leftPane->mapFromGlobal(globalPos));
    const bool inRight = m_rightPane && m_rightPane->isVisible()
                         && m_rightPane->rect().contains(m_rightPane->mapFromGlobal(globalPos));
    const int target = inRight ? 1 : (inLeft ? 0 : -1);
    if (target < 0) {
        return;
    }
    if (commands::PaneController *pane = m_workspace->pane(target)) {
        pane->openInNewTab(path);
    }
}

void MainWindow::openCommandPalette()
{
    CommandPaletteDialog dialog(m_commands, this);
    dialog.exec();
}

void MainWindow::openTrashDialog()
{
    TrashDialog dialog(m_trash, this);
    dialog.exec();
}

void MainWindow::openColumnSettings()
{
    commands::PaneController *pane =
        m_workspace ? m_workspace->pane(m_workspace->activePane()) : nullptr;
    if (!pane) {
        return;
    }
    ColumnSettingsDialog dialog(pane, this);
    dialog.exec();
}

void MainWindow::openContextMenuDialog()
{
    if (!m_workspace || !m_workspace->contextMenuController()) {
        return;
    }
    ContextMenuDialog dialog(m_workspace->contextMenuController(), this);
    dialog.exec();
}

void MainWindow::openMetadataFilter()
{
    commands::PaneController *pane = activePane();
    if (!pane) {
        return;
    }
    const domain::TabState &tab = pane->currentTab();
    MetadataFilterDialog dialog(tab.starOnly, tab.colorFilter, tab.tagFilter, this);
    if (dialog.exec() != QDialog::Accepted) {
        return;
    }
    pane->setStarOnly(dialog.starOnly());
    pane->setColorFilter(dialog.color());
    pane->setTagFilter(dialog.tag());
}

void MainWindow::editTextAction()
{
    commands::PaneController *pane = activePane();
    if (!pane || pane->isRemoteTab()) {
        QMessageBox::information(this, tr("编辑"),
                                 tr("远程文件请先下载到本地后再编辑。"));
        return;
    }
    const QStringList paths = pane->selectedPaths();
    if (paths.isEmpty()) {
        QMessageBox::information(this, tr("编辑"), tr("请先选择要编辑的文件。"));
        return;
    }
    if (paths.size() != 1) {
        QMessageBox::information(this, tr("编辑"), tr("请只选择一个文件进行编辑。"));
        return;
    }
    const QString path = paths.first();
    if (!commands::TextEditController::isEditableText(path)) {
        QMessageBox::information(this, tr("编辑"),
                                 tr("仅支持编辑常见的纯文本、脚本与标记文件（txt/md/json/py/cpp 等），"
                                    "不支持二进制文件。"));
        return;
    }
    QString text;
    bool hadBom = false;
    QString error;
    if (!commands::TextEditController::read(path, &text, &hadBom, &error)) {
        QMessageBox::warning(this, tr("编辑"), error);
        return;
    }
    TextEditorDialog dialog(path, miaolan::path::displayName(path), text, hadBom, this);
    dialog.exec();
    if (dialog.saved()) {
        pane->refresh();
    }
}

void MainWindow::openDiffDialog()
{
    const QString left = QFileDialog::getOpenFileName(this, tr("选择左侧文件"));
    if (left.isEmpty()) {
        return;
    }
    const QString right = QFileDialog::getOpenFileName(this, tr("选择右侧文件"));
    if (right.isEmpty()) {
        return;
    }

    QStringList leftLines;
    QStringList rightLines;
    QString error;
    if (!m_diff->loadLines(left, &leftLines, &error)) {
        QMessageBox::warning(this, tr("文件对比"), error);
        return;
    }
    if (!m_diff->loadLines(right, &rightLines, &error)) {
        QMessageBox::warning(this, tr("文件对比"), error);
        return;
    }
    DiffDialog dialog(left, right, leftLines, rightLines, this);
    dialog.exec();
}

} // namespace ui
} // namespace miaolan
