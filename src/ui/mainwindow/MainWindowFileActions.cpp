#include "ui/mainwindow/MainWindow.h"

#include "commands/CommandRegistry.h"
#include "commands/FileActions.h"
#include "commands/PaneController.h"
#include "commands/WorkspaceController.h"
#include "infra/PathUtils.h"
#include "ui/dialogs/OpenWithDialog.h"
#include "ui/dialogs/PropertiesDialog.h"
#include "ui/operations/OperationUi.h"

#include <QInputDialog>
#include <QLineEdit>
#include <QMessageBox>
#include <functional>
#include <utility>

namespace miaolan {
namespace ui {

commands::PaneController *MainWindow::activePane() const
{
    return m_workspace ? m_workspace->pane(m_workspace->activePane()) : nullptr;
}

commands::FileActions *MainWindow::fileActions() const
{
    return m_workspace ? m_workspace->fileActions() : nullptr;
}

QStringList MainWindow::selectedPathsOrWarn()
{
    commands::PaneController *pane = activePane();
    const QStringList paths = pane ? pane->selectedPaths() : QStringList();
    if (paths.isEmpty()) {
        QMessageBox::information(this, tr("提示"), tr("请先选择要操作的项目。"));
    }
    return paths;
}

void MainWindow::registerFileCommands()
{
    auto add = [this](const QString &id, const QString &title, std::function<void()> handler) {
        m_commands->registerCommand(id, title, std::move(handler));
    };
    add(QStringLiteral("file.open"), tr("打开"), [this]() { openSelection(); });
    add(QStringLiteral("file.open_with"), tr("打开方式…"), [this]() { openSelectionWith(); });
    add(QStringLiteral("file.view_image"), tr("查看图片…"), [this]() { viewImagesAction(); });
    add(QStringLiteral("file.copy"), tr("复制"), [this]() { copySelectionAction(); });
    add(QStringLiteral("file.cut"), tr("剪切"), [this]() { cutSelectionAction(); });
    add(QStringLiteral("file.paste"), tr("粘贴"), [this]() { pasteSelectionAction(); });
    add(QStringLiteral("file.rename"), tr("重命名"), [this]() { renameSelectionAction(); });
    add(QStringLiteral("file.batch_rename"), tr("批量重命名…"),
        [this]() { batchRenameAction(); });
    add(QStringLiteral("file.trash"), tr("删除到回收站"), [this]() { trashSelectionAction(); });
    add(QStringLiteral("file.delete"), tr("永久删除"), [this]() { deleteSelectionAction(); });
    add(QStringLiteral("file.properties"), tr("属性"), [this]() { showPropertiesAction(); });
    add(QStringLiteral("file.new_folder"), tr("新建文件夹"), [this]() { newFolderAction(); });
    add(QStringLiteral("file.new_file"), tr("新建文件"), [this]() { newFileAction(); });
    add(QStringLiteral("file.undo"), tr("撤销"), [this]() { undoAction(); });
    add(QStringLiteral("edit.select_pattern"), tr("按模式选择…"),
        [this]() { selectByPatternAction(); });

    // 文件操作进度/冲突对话框由 OperationUi 监听 FileActions 信号驱动。
    new OperationUi(m_workspace->fileActions(), this);
}

void MainWindow::openSelection()
{
    const QStringList paths = selectedPathsOrWarn();
    if (paths.isEmpty() || !fileActions()) {
        return;
    }
    commands::PaneController *pane = activePane();
    if (paths.size() == 1) {
        const domain::EntryProperties props = commands::FileActions::inspect(paths.first());
        if (props.isDir) {
            if (pane) {
                pane->openPath(paths.first());
            }
            return;
        }
    }
    for (const QString &item : paths) {
        const domain::EntryProperties props = commands::FileActions::inspect(item);
        if (props.isDir) {
            continue;
        }
        QString error;
        if (!fileActions()->openPath(item, &error) && !error.isEmpty()) {
            QMessageBox::warning(this, tr("打开失败"), error);
        }
    }
}

void MainWindow::openSelectionWith()
{
    const QStringList paths = selectedPathsOrWarn();
    if (paths.isEmpty() || !fileActions()) {
        return;
    }
    if (paths.size() != 1) {
        QMessageBox::information(this, tr("打开方式"), tr("请选择单个文件。"));
        return;
    }
    if (commands::FileActions::inspect(paths.first()).isDir) {
        QMessageBox::information(this, tr("打开方式"), tr("文件夹不支持选择打开方式。"));
        return;
    }
    const QList<commands::FileActions::AppChoice> apps = fileActions()->applications();
    if (apps.isEmpty()) {
        QMessageBox::information(this, tr("打开方式"), tr("未找到可用的应用。"));
        return;
    }
    QList<OpenWithDialog::AppItem> items;
    for (const commands::FileActions::AppChoice &app : apps) {
        OpenWithDialog::AppItem item;
        item.name = app.name;
        item.exec = app.exec;
        items.append(item);
    }
    OpenWithDialog dialog(items, this);
    if (dialog.exec() != QDialog::Accepted) {
        return;
    }
    const OpenWithDialog::AppItem selected = dialog.selectedApp();
    if (selected.exec.isEmpty()) {
        return;
    }
    QString error;
    if (!fileActions()->openWith(paths.first(), selected.exec, &error)) {
        QMessageBox::warning(this, tr("打开失败"), error);
    }
}

void MainWindow::copySelectionAction()
{
    const QStringList paths = selectedPathsOrWarn();
    if (paths.isEmpty() || !fileActions()) {
        return;
    }
    fileActions()->copyPaths(paths);
}

void MainWindow::cutSelectionAction()
{
    const QStringList paths = selectedPathsOrWarn();
    if (paths.isEmpty() || !fileActions()) {
        return;
    }
    fileActions()->cutPaths(paths);
}

void MainWindow::pasteSelectionAction()
{
    commands::PaneController *pane = activePane();
    if (pane && fileActions()) {
        fileActions()->pasteInto(pane->currentTab().path);
    }
}

void MainWindow::renameSelectionAction()
{
    const QStringList paths = selectedPathsOrWarn();
    if (paths.isEmpty() || !fileActions()) {
        return;
    }
    if (paths.size() != 1) {
        QMessageBox::information(this, tr("重命名"), tr("一次只能重命名一个项目。"));
        return;
    }
    const QString oldName = path::displayName(paths.first());
    bool accepted = false;
    const QString newName = QInputDialog::getText(this, tr("重命名"), tr("新名称："),
                                                  QLineEdit::Normal, oldName, &accepted);
    if (!accepted) {
        return;
    }
    const QString cleaned = newName.trimmed();
    if (cleaned.isEmpty() || cleaned == oldName) {
        return;
    }
    fileActions()->renamePath(paths.first(), cleaned);
}

void MainWindow::trashSelectionAction()
{
    const QStringList paths = selectedPathsOrWarn();
    if (paths.isEmpty() || !fileActions()) {
        return;
    }
    fileActions()->trashPaths(paths);
}

void MainWindow::deleteSelectionAction()
{
    const QStringList paths = selectedPathsOrWarn();
    if (paths.isEmpty() || !fileActions()) {
        return;
    }
    const QMessageBox::StandardButton answer = QMessageBox::warning(
        this, tr("永久删除"),
        tr("确定永久删除选中的 %1 个项目吗？\n此操作无法撤销。").arg(paths.size()),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (answer == QMessageBox::Yes) {
        fileActions()->deletePaths(paths);
    }
}

void MainWindow::showPropertiesAction()
{
    const QStringList paths = selectedPathsOrWarn();
    if (paths.isEmpty()) {
        return;
    }
    QList<domain::EntryProperties> items;
    for (const QString &item : paths) {
        items.append(commands::FileActions::inspect(item));
    }
    PropertiesDialog dialog(items, this);
    dialog.exec();
}

void MainWindow::newFolderAction()
{
    commands::PaneController *pane = activePane();
    if (!pane || !fileActions()) {
        return;
    }
    bool accepted = false;
    const QString name = QInputDialog::getText(this, tr("新建文件夹"), tr("名称："),
                                               QLineEdit::Normal, tr("新建文件夹"), &accepted);
    if (accepted && !name.trimmed().isEmpty()) {
        fileActions()->createFolder(pane->currentTab().path, name.trimmed());
    }
}

void MainWindow::newFileAction()
{
    commands::PaneController *pane = activePane();
    if (!pane || !fileActions()) {
        return;
    }
    bool accepted = false;
    const QString name = QInputDialog::getText(this, tr("新建文件"), tr("名称："),
                                               QLineEdit::Normal, tr("新建文件"), &accepted);
    if (accepted && !name.trimmed().isEmpty()) {
        fileActions()->createFile(pane->currentTab().path, name.trimmed());
    }
}

void MainWindow::selectByPatternAction()
{
    commands::PaneController *pane = activePane();
    if (!pane) {
        return;
    }
    bool accepted = false;
    const QString pattern = QInputDialog::getText(
        this, tr("按模式选择"), tr("文件名模式（子串、* ? 通配符或 /正则/）："),
        QLineEdit::Normal, QString(), &accepted);
    if (accepted) {
        pane->selectByPattern(pattern);
    }
}

void MainWindow::undoAction()
{
    if (!fileActions() || !fileActions()->canUndo()) {
        QMessageBox::information(this, tr("撤销"), tr("没有可撤销的操作。"));
        return;
    }
    const QMessageBox::StandardButton answer = QMessageBox::question(
        this, tr("撤销"),
        tr("确定撤销以下操作吗？\n\n%1").arg(fileActions()->undoDescription()),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes);
    if (answer == QMessageBox::Yes) {
        fileActions()->undo();
    }
}

} // namespace ui
} // namespace miaolan
