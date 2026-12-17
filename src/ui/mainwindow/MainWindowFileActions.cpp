#include "ui/mainwindow/MainWindow.h"

#include "commands/CommandRegistry.h"
#include "commands/FileActions.h"
#include "commands/PaneController.h"
#include "commands/WorkspaceController.h"
#include "infra/PathUtils.h"
#include "ui/dialogs/OpenWithDialog.h"
#include "ui/dialogs/PropertiesDialog.h"
#include "ui/operations/OperationUi.h"
#include "ui/pane/PaneWidget.h"

#include <QInputDialog>
#include <QKeySequence>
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

PaneWidget *MainWindow::activePaneWidget() const
{
    if (!m_workspace) {
        return nullptr;
    }
    return m_workspace->activePane() == 0 ? m_leftPane : m_rightPane;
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

bool MainWindow::ensureWritableLocation()
{
    commands::PaneController *pane = activePane();
    if (pane && pane->isRemoteTab()) {
        QMessageBox::information(
            this, tr("远程目录"),
            tr("当前面板是远程目录，请使用右键菜单或工具栏的远程操作（上传、下载、新建文件夹、重命名、删除）。"));
        return false;
    }
    if (pane && commands::FileActions::isArchivePseudoPath(pane->currentTab().path)) {
        QMessageBox::information(this, tr("只读浏览"),
                                 tr("压缩包内为只读浏览，请先解压后再操作。"));
        return false;
    }
    return true;
}

void MainWindow::registerFileCommands()
{
    auto add = [this](const QString &id, const QString &title, std::function<void()> handler,
                      const QKeySequence &shortcut = QKeySequence()) {
        m_commands->registerCommand(id, title, std::move(handler), shortcut);
    };
    const auto key = [](const char *text) { return QKeySequence(QString::fromLatin1(text)); };
    add(QStringLiteral("file.open"), tr("打开"), [this]() { openSelection(); });
    add(QStringLiteral("file.open_with"), tr("打开方式…"), [this]() { openSelectionWith(); });
    add(QStringLiteral("file.view_image"), tr("查看图片…"), [this]() { viewImagesAction(); });
    add(QStringLiteral("file.convert_images"), tr("图片格式转换…"),
        [this]() { convertImagesAction(); });
    add(QStringLiteral("file.copy"), tr("复制"), [this]() { copySelectionAction(); },
        key("Ctrl+C"));
    add(QStringLiteral("file.cut"), tr("剪切"), [this]() { cutSelectionAction(); },
        key("Ctrl+X"));
    add(QStringLiteral("file.paste"), tr("粘贴"), [this]() { pasteSelectionAction(); },
        key("Ctrl+V"));
    add(QStringLiteral("file.rename"), tr("重命名"), [this]() { renameSelectionAction(); },
        key("F2"));
    add(QStringLiteral("file.batch_rename"), tr("批量重命名…"),
        [this]() { batchRenameAction(); });
    add(QStringLiteral("file.extract_here"), tr("解压到此处"),
        [this]() { extractArchiveAction(false); });
    add(QStringLiteral("file.extract_to_folder"), tr("解压到文件夹"),
        [this]() { extractArchiveAction(true); });
    registerArchiveImportCommand();
    add(QStringLiteral("file.trash"), tr("删除到回收站"), [this]() { trashSelectionAction(); },
        key("Delete"));
    add(QStringLiteral("file.delete"), tr("永久删除"), [this]() { deleteSelectionAction(); },
        key("Shift+Delete"));
    add(QStringLiteral("file.properties"), tr("属性"), [this]() { showPropertiesAction(); },
        key("Alt+Return"));
    add(QStringLiteral("file.new_folder"), tr("新建文件夹"), [this]() { newFolderAction(); },
        key("Ctrl+Shift+N"));
    add(QStringLiteral("file.new_file"), tr("空白文件"), [this]() { newFileAction(); });
    add(QStringLiteral("file.new_text"), tr("文本文档"),
        [this]() { newDocumentAction(static_cast<int>(commands::FileActions::NewDocKind::Text)); });
    add(QStringLiteral("file.new_markdown"), tr("Markdown 文档"),
        [this]() { newDocumentAction(static_cast<int>(commands::FileActions::NewDocKind::Markdown)); });
    add(QStringLiteral("file.new_docx"), tr("Word 文档"),
        [this]() { newDocumentAction(static_cast<int>(commands::FileActions::NewDocKind::Word)); });
    add(QStringLiteral("file.new_xlsx"), tr("Excel 表格"),
        [this]() { newDocumentAction(static_cast<int>(commands::FileActions::NewDocKind::Excel)); });
    add(QStringLiteral("file.new_pptx"), tr("PowerPoint 演示文稿"),
        [this]() { newDocumentAction(static_cast<int>(commands::FileActions::NewDocKind::PowerPoint)); });
    add(QStringLiteral("file.compress"), tr("压缩…"), [this]() { compressDialogAction(); });
    add(QStringLiteral("file.compress_zip"), tr("压缩为 ZIP"), [this]() { compressSelectionAction(QStringLiteral("zip")); });
    add(QStringLiteral("file.compress_targz"), tr("压缩为 tar.gz"), [this]() { compressSelectionAction(QStringLiteral("tar.gz")); });
    add(QStringLiteral("file.burn"), tr("刻录 / 制作镜像…"), [this]() { burnSelectionAction(); });
    add(QStringLiteral("file.checksum"), tr("文件摘要（校验和）…"),
        [this]() { checksumAction(); });
    add(QStringLiteral("file.undo"), tr("撤销"), [this]() { undoAction(); }, key("Ctrl+Z"));
    add(QStringLiteral("edit.select_pattern"), tr("按模式选择…"),
        [this]() { selectByPatternAction(); });
    add(QStringLiteral("edit.select_same_type"), tr("选择同类项"), [this]() {
        if (commands::PaneController *pane = activePane()) {
            pane->selectSameType();
        }
    });
    add(QStringLiteral("edit.focus_filter"), tr("快速过滤"), [this]() {
        if (PaneWidget *widget = activePaneWidget()) {
            widget->focusFilter();
        }
    }, key("Ctrl+F"));
    add(QStringLiteral("edit.copy_path"), tr("复制完整路径"), [this]() {
        if (commands::PaneController *pane = activePane()) {
            commands::FileActions::copyPathsText(pane->selectedPaths());
        }
    }, key("Ctrl+Shift+C"));
    add(QStringLiteral("edit.copy_name"), tr("复制文件名"), [this]() {
        if (commands::PaneController *pane = activePane()) {
            commands::FileActions::copyNamesText(pane->selectedPaths());
        }
    });
    add(QStringLiteral("edit.copy_base_name"), tr("复制名称（不含扩展名）"), [this]() {
        if (commands::PaneController *pane = activePane()) {
            commands::FileActions::copyBaseNamesText(pane->selectedPaths());
        }
    });
    add(QStringLiteral("edit.copy_dir_path"), tr("复制所在文件夹路径"), [this]() {
        if (commands::PaneController *pane = activePane()) {
            commands::FileActions::copyParentDirsText(pane->selectedPaths());
        }
    });
    add(QStringLiteral("tools.open_terminal"), tr("在此打开终端"),
        [this]() { openTerminalAction(); });

    // 文件操作进度/冲突对话框由 OperationUi 监听 FileActions 信号驱动。
    new OperationUi(m_workspace->fileActions(), this);
}

void MainWindow::openSelectionWith()
{
    const QStringList paths = selectedPathsOrWarn();
    if (paths.isEmpty() || !fileActions()) {
        return;
    }
    if (activePane() && activePane()->isRemoteTab()) {
        QMessageBox::information(this, tr("打开方式"),
                                 tr("远程文件请先下载到本地后再选择打开方式。"));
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
    const QList<commands::FileActions::AppChoice> apps = fileActions()->applicationsFor(paths.first());
    if (apps.isEmpty()) {
        QMessageBox::information(this, tr("打开方式"), tr("未找到可用的应用。"));
        return;
    }
    QList<OpenWithDialog::AppItem> items;
    for (const commands::FileActions::AppChoice &app : apps) {
        OpenWithDialog::AppItem item;
        item.name = app.name;
        item.exec = app.exec;
        item.note = app.note == QStringLiteral("系统默认") ? tr("系统默认")
                    : app.note == QStringLiteral("系统推荐") ? tr("系统推荐")
                                                             : QString();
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

void MainWindow::showPropertiesAction()
{
    commands::PaneController *pane = activePane();
    if (pane && pane->isRemoteTab()) {
        QMessageBox::information(this, tr("属性"),
                                 tr("远程文件暂不支持查看与修改本地属性，请先下载到本地。"));
        return;
    }
    const QStringList paths = selectedPathsOrWarn();
    if (paths.isEmpty()) {
        return;
    }
    QList<domain::EntryProperties> items;
    for (const QString &item : paths) {
        items.append(commands::FileActions::inspect(item));
    }
    PropertiesDialog dialog(items, this);
    if (dialog.exec() == QDialog::Accepted) {
        refreshPanesForFileTypes();
    }
}

void MainWindow::newFolderAction()
{
    if (tryArchiveNewFolder()) return;
    commands::PaneController *pane = activePane();
    if (pane && pane->isRemoteTab()) {
        if (PaneWidget *widget = activePaneWidget()) {
            widget->newRemoteFolder();
        }
        return;
    }
    if (!pane || !fileActions() || !ensureWritableLocation()) {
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
    if (tryArchiveNewFile(-1)) return;
    commands::PaneController *pane = activePane();
    if (!pane || !fileActions() || !ensureWritableLocation()) {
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
