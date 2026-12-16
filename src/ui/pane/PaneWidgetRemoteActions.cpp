#include "ui/pane/PaneWidget.h"

#include "commands/FileActions.h"
#include "commands/PaneController.h"
#include "commands/RemoteController.h"
#include "commands/WorkspaceController.h"
#include "domain/RemoteModels.h"
#include "infra/PathUtils.h"

#include <QAction>
#include <QFileDialog>
#include <QMenu>
#include <QMessageBox>
#include <QStringList>

namespace miaolan {
namespace ui {
namespace {

commands::RemoteController *remoteOf(commands::WorkspaceController *workspace)
{
    return workspace ? workspace->remoteController() : nullptr;
}

// 下载目标：对面面板若是本地目录则下载到该目录，否则落到用户主目录。
QString localDownloadDirFor(const commands::WorkspaceController *workspace, int selfIndex)
{
    commands::PaneController *other = workspace ? workspace->pane(1 - selfIndex) : nullptr;
    if (other && !other->isRemoteTab() && !other->currentTab().path.isEmpty()
        && !commands::FileActions::isArchivePseudoPath(other->currentTab().path)) {
        return other->currentTab().path;
    }
    return commands::RemoteController::defaultDownloadDir();
}

bool isLocalUploadable(const QString &path)
{
    if (path.isEmpty() || domain::isRemoteTabPath(path)
        || commands::FileActions::isArchivePseudoPath(path)) {
        return false;
    }
    return !commands::FileActions::inspect(path).isDir;
}

} // namespace

void PaneWidget::uploadFilesToCurrentRemote()
{
    commands::PaneController *ctrl = controller();
    commands::RemoteController *remote = remoteOf(m_workspace);
    if (!ctrl || !remote || !ctrl->isRemoteTab()) {
        return;
    }
    QString connectionId;
    QString remoteDir;
    if (!domain::parseRemoteTabPath(ctrl->currentTab().path, &connectionId, &remoteDir)) {
        return;
    }
    const QStringList files = QFileDialog::getOpenFileNames(
        this, tr("选择要上传的文件"), QString(), tr("所有文件 (*)"));
    if (files.isEmpty()) {
        return;
    }
    const quint64 requestId = remote->uploadRemote(connectionId, files, remoteDir);
    m_pendingRemote.insert(requestId);
}

void PaneWidget::pasteIntoRemote()
{
    commands::PaneController *ctrl = controller();
    commands::RemoteController *remote = remoteOf(m_workspace);
    if (!ctrl || !remote || !ctrl->isRemoteTab() || !m_workspace->fileActions()) {
        return;
    }
    const QStringList clip = m_workspace->fileActions()->clipboardPaths();
    if (clip.isEmpty()) {
        QMessageBox::information(this, tr("上传"), tr("剪贴板为空，没有可上传的文件。"));
        return;
    }
    QStringList uploads;
    for (const QString &item : clip) {
        if (isLocalUploadable(item)) {
            uploads.append(item);
        }
    }
    if (uploads.isEmpty()) {
        QMessageBox::information(this, tr("上传"),
                                 tr("剪贴板中没有可上传的本地文件（文件夹与远程项目暂不支持）。"));
        return;
    }
    QString connectionId;
    QString remoteDir;
    if (!domain::parseRemoteTabPath(ctrl->currentTab().path, &connectionId, &remoteDir)) {
        return;
    }
    const quint64 requestId = remote->uploadRemote(connectionId, uploads, remoteDir);
    m_pendingRemote.insert(requestId);
}

void PaneWidget::appendUploadToRemoteAction(QMenu *menu)
{
    commands::PaneController *ctrl = controller();
    commands::PaneController *other = m_workspace ? m_workspace->pane(1 - m_paneIndex) : nullptr;
    if (!menu || !ctrl || !other || !other->isRemoteTab() || ctrl->isRemoteTab()) {
        return;
    }
    if (ctrl->entries().isEmpty()) {
        return;
    }
    QAction *action = menu->addAction(tr("上传所选到远程面板"));
    action->setToolTip(other->currentTab().path);
    connect(action, &QAction::triggered, this, &PaneWidget::uploadSelectedToRemotePane);
}

void PaneWidget::uploadSelectedToRemotePane()
{
    commands::PaneController *ctrl = controller();
    commands::PaneController *other = m_workspace ? m_workspace->pane(1 - m_paneIndex) : nullptr;
    commands::RemoteController *remote = remoteOf(m_workspace);
    if (!ctrl || !other || !remote || !other->isRemoteTab()) {
        return;
    }
    QString connectionId;
    QString remoteDir;
    if (!domain::parseRemoteTabPath(other->currentTab().path, &connectionId, &remoteDir)) {
        return;
    }
    QStringList uploads;
    for (const domain::FileEntry &entry : ctrl->entries()) {
        if (!ctrl->selectedNames().contains(entry.name) || entry.isDir) {
            continue;
        }
        uploads.append(path::child(ctrl->currentTab().path, entry.name));
    }
    if (uploads.isEmpty()) {
        QMessageBox::information(this, tr("上传"),
                                 tr("请选择要上传的本地文件（文件夹暂不支持上传）。"));
        return;
    }
    const quint64 requestId = remote->uploadRemote(connectionId, uploads, remoteDir);
    m_pendingRemote.insert(requestId);
}

bool PaneWidget::handleRemoteDrop(const QStringList &paths, const QString &targetDir)
{
    commands::RemoteController *remote = remoteOf(m_workspace);
    if (!remote) {
        return false;
    }
    if (domain::isRemoteTabPath(targetDir)) {
        QString connectionId;
        QString remoteDir;
        if (!domain::parseRemoteTabPath(targetDir, &connectionId, &remoteDir)) {
            return true;
        }
        QStringList local;
        for (const QString &item : paths) {
            if (!domain::isRemoteTabPath(item)
                && !commands::FileActions::isArchivePseudoPath(item)) {
                local.append(item);
            }
        }
        if (local.isEmpty()) {
            QMessageBox::information(this, tr("上传"),
                                     tr("暂不支持在远程目录之间直接传输，请先下载到本地。"));
            return true;
        }
        m_pendingRemote.insert(remote->uploadRemote(connectionId, local, remoteDir));
        return true;
    }
    QStringList remotePaths;
    QString connectionId;
    bool hasRemote = false;
    for (const QString &item : paths) {
        if (!domain::isRemoteTabPath(item)) {
            continue;
        }
        QString conn;
        QString remotePath;
        if (!domain::parseRemoteTabPath(item, &conn, &remotePath)) {
            continue;
        }
        if (!hasRemote) {
            connectionId = conn;
            hasRemote = true;
        }
        if (conn == connectionId) {
            remotePaths.append(remotePath);
        }
    }
    if (!hasRemote) {
        return false;
    }
    if (commands::FileActions::isArchivePseudoPath(targetDir)) {
        QMessageBox::information(this, tr("下载"), tr("压缩包内为只读浏览，不能写入文件。"));
        return true;
    }
    if (remotePaths.isEmpty()) {
        return true;
    }
    auto isRemoteDirectory = [this, connectionId](const QString &remotePath) {
        const QString parent = domain::parentRemotePath(remotePath);
        const QString name = remotePath.mid(remotePath.lastIndexOf(QLatin1Char('/')) + 1);
        for (int i = 0; i < 2; ++i) {
            commands::PaneController *pane = m_workspace ? m_workspace->pane(i) : nullptr;
            if (!pane || !pane->isRemoteTab() || pane->remoteConnectionId() != connectionId
                || pane->remoteCurrentPath() != parent) {
                continue;
            }
            for (const domain::FileEntry &entry : pane->entries()) {
                if (entry.name == name) {
                    return entry.isDir;
                }
            }
        }
        return false;
    };
    QStringList files;
    for (const QString &remotePath : remotePaths) {
        if (!isRemoteDirectory(remotePath)) {
            files.append(remotePath);
        }
    }
    if (files.isEmpty()) {
        QMessageBox::information(
            this, tr("下载"),
            tr("远程文件夹暂不支持整目录下载，请进入文件夹后选择其中的文件。"));
        return true;
    }
    m_pendingRemote.insert(remote->downloadRemote(connectionId, files, targetDir));
    return true;
}

void PaneWidget::showRemoteContextMenu(const QPoint &globalPos, int entryIndex)
{
    commands::PaneController *ctrl = controller();
    commands::RemoteController *remote = remoteOf(m_workspace);
    if (!ctrl || !remote || !ctrl->isRemoteTab()) {
        return;
    }
    QMenu menu(this);
    auto add = [&menu](const QString &text) {
        QAction *action = menu.addAction(text);
        return action;
    };
    const bool hasEntry = entryIndex >= 0 && entryIndex < ctrl->entries().size();
    const int selectedCount = ctrl->selectedCount();
    const QString targetDir = localDownloadDirFor(m_workspace, m_paneIndex);

    if (hasEntry) {
        const domain::FileEntry entry = ctrl->entries().at(entryIndex);
        QAction *openAction = add(entry.isDir ? tr("打开") : tr("下载到本地"));
        connect(openAction, &QAction::triggered, this, [this, ctrl, entry]() {
            if (entry.isDir) {
                ctrl->openPath(path::child(ctrl->currentTab().path, entry.name));
            } else {
                downloadRemoteNames(QStringList{entry.name},
                                    localDownloadDirFor(m_workspace, m_paneIndex));
            }
        });
        menu.addSeparator();
        QAction *downloadAction = add(tr("下载所选"));
        downloadAction->setToolTip(tr("下载到：%1").arg(targetDir));
        downloadAction->setEnabled(selectedCount > 0);
        connect(downloadAction, &QAction::triggered, this, [this, ctrl, targetDir]() {
            const QStringList names = ctrl->selectedNames();
            downloadRemoteNames(names, targetDir);
        });
        QAction *uploadAction = add(tr("上传文件到此目录…"));
        connect(uploadAction, &QAction::triggered, this, &PaneWidget::uploadFilesToCurrentRemote);
        menu.addSeparator();
        QAction *newDirAction = add(tr("新建文件夹…"));
        connect(newDirAction, &QAction::triggered, this, &PaneWidget::newRemoteFolder);
        QAction *renameAction = add(tr("重命名…"));
        renameAction->setEnabled(selectedCount == 1);
        connect(renameAction, &QAction::triggered, this, &PaneWidget::renameRemoteSelection);
        QAction *deleteAction = add(tr("删除"));
        deleteAction->setEnabled(selectedCount > 0);
        connect(deleteAction, &QAction::triggered, this, &PaneWidget::deleteRemoteSelection);
    } else {
        QAction *uploadAction = add(tr("上传文件到此目录…"));
        connect(uploadAction, &QAction::triggered, this, &PaneWidget::uploadFilesToCurrentRemote);
        QAction *newDirAction = add(tr("新建文件夹…"));
        connect(newDirAction, &QAction::triggered, this, &PaneWidget::newRemoteFolder);
        QAction *pasteAction = add(tr("上传剪贴板中的文件"));
        pasteAction->setEnabled(m_workspace && m_workspace->fileActions()
                                && m_workspace->fileActions()->hasClipboard());
        connect(pasteAction, &QAction::triggered, this, &PaneWidget::pasteIntoRemote);
    }
    menu.addSeparator();
    QAction *selectAllAction = add(tr("全选"));
    connect(selectAllAction, &QAction::triggered, this, [ctrl]() { ctrl->selectAll(); });
    QAction *refreshAction = add(tr("刷新"));
    connect(refreshAction, &QAction::triggered, this, [ctrl]() { ctrl->refresh(); });
    menu.exec(globalPos);
}

} // namespace ui
} // namespace miaolan
