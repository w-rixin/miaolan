#include "ui/mainwindow/MainWindow.h"

#include "commands/CommandRegistry.h"
#include "commands/FileActions.h"
#include "commands/PaneController.h"
#include "infra/PathUtils.h"

#include <QFileDialog>
#include <QInputDialog>
#include <QLineEdit>
#include <QMessageBox>
#include <QStringList>

namespace miaolan {
namespace ui {
namespace {

// 当前面板处于压缩包内时返回其目录伪路径，否则返回空串。
QString archiveDirOf(commands::PaneController *pane)
{
    if (!pane || pane->isRemoteTab()) {
        return QString();
    }
    const QString current = pane->currentTab().path;
    return commands::FileActions::isArchivePseudoPath(current) ? current : QString();
}

} // namespace

void MainWindow::registerArchiveImportCommand()
{
    m_commands->registerCommand(QStringLiteral("file.archive_import"), tr("导入文件到压缩包…"),
                                [this]() { tryArchiveImport(); });
}

bool MainWindow::tryArchiveNewFolder()
{
    const QString dir = archiveDirOf(activePane());
    if (dir.isEmpty() || !fileActions()) {
        return false;
    }
    bool accepted = false;
    const QString name =
        QInputDialog::getText(this, tr("新建文件夹"), tr("包内文件夹名称："), QLineEdit::Normal,
                              tr("新建文件夹"), &accepted);
    if (accepted && !name.trimmed().isEmpty()) {
        fileActions()->archiveCreateFolder(dir, name.trimmed());
    }
    return true;
}

bool MainWindow::tryArchiveNewFile(int kind)
{
    const QString dir = archiveDirOf(activePane());
    if (dir.isEmpty() || !fileActions()) {
        return false;
    }
    QString defaultName = tr("新建文件");
    QString extension;
    if (kind >= 0) {
        const auto docKind = static_cast<commands::FileActions::NewDocKind>(kind);
        defaultName = commands::FileActions::documentDefaultName(docKind);
        extension = commands::FileActions::documentExtension(docKind);
    }
    bool accepted = false;
    QString name = QInputDialog::getText(this, tr("新建文件"), tr("包内文件名称："),
                                         QLineEdit::Normal, defaultName + extension, &accepted);
    if (!accepted) {
        return true;
    }
    name = name.trimmed();
    if (name.isEmpty()) {
        return true;
    }
    if (!extension.isEmpty() && !name.endsWith(extension, Qt::CaseInsensitive)) {
        name += extension;
    }
    if (kind >= 0) {
        fileActions()->archiveCreateDocument(dir, name,
                                             static_cast<commands::FileActions::NewDocKind>(kind));
    } else {
        fileActions()->archiveCreateFile(dir, name);
    }
    return true;
}

bool MainWindow::tryArchiveRename()
{
    const QString dir = archiveDirOf(activePane());
    if (dir.isEmpty() || !fileActions()) {
        return false;
    }
    const QStringList paths = selectedPathsOrWarn();
    if (paths.size() != 1) {
        QMessageBox::information(this, tr("重命名"), tr("一次只能重命名一个项目。"));
        return true;
    }
    const QString oldName = path::displayName(paths.first());
    bool accepted = false;
    const QString newName = QInputDialog::getText(this, tr("重命名"), tr("包内新名称："),
                                                  QLineEdit::Normal, oldName, &accepted);
    if (accepted && !newName.trimmed().isEmpty() && newName.trimmed() != oldName) {
        fileActions()->archiveRename(paths.first(), newName.trimmed());
    }
    return true;
}

bool MainWindow::tryArchiveDelete(bool permanent)
{
    const QString dir = archiveDirOf(activePane());
    if (dir.isEmpty() || !fileActions()) {
        return false;
    }
    const QStringList paths = selectedPathsOrWarn();
    if (paths.isEmpty()) {
        return true;
    }
    const QString question =
        permanent
            ? tr("确定从压缩包中永久删除选中的 %1 个项目吗？\n此操作会重新打包，无法撤销。")
            : tr("确定从压缩包中删除选中的 %1 个项目吗？\n此操作会重新打包，无法撤销。");
    const QMessageBox::StandardButton answer = QMessageBox::question(
        this, tr("删除压缩包内项目"), question.arg(paths.size()),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (answer == QMessageBox::Yes) {
        fileActions()->archiveRemove(paths);
    }
    return true;
}

bool MainWindow::tryArchivePaste()
{
    const QString dir = archiveDirOf(activePane());
    if (dir.isEmpty() || !fileActions()) {
        return false;
    }
    fileActions()->archiveImportClipboard(dir);
    return true;
}

bool MainWindow::tryArchiveImport()
{
    const QString dir = archiveDirOf(activePane());
    if (dir.isEmpty() || !fileActions()) {
        return false;
    }
    const QStringList paths = QFileDialog::getOpenFileNames(
        this, tr("导入文件到压缩包"), QString(), tr("所有文件 (*.*)"));
    if (!paths.isEmpty()) {
        fileActions()->archiveImport(paths, dir);
    }
    return true;
}

} // namespace ui
} // namespace miaolan
