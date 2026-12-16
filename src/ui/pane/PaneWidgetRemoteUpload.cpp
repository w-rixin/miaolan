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

bool isLocalUploadable(const QString &path)
{
    if (path.isEmpty() || domain::isRemoteTabPath(path)
        || commands::FileActions::isArchivePseudoPath(path)) {
        return false;
    }
    return true;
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

void PaneWidget::uploadFolderToCurrentRemote()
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
    const QString folder =
        QFileDialog::getExistingDirectory(this, tr("选择要上传的文件夹"));
    if (folder.isEmpty()) {
        return;
    }
    const quint64 requestId = remote->uploadRemote(connectionId, QStringList{folder}, remoteDir);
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
        QMessageBox::information(this, tr("上传"), tr("剪贴板中没有可上传的本地文件或文件夹。"));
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
    const QString baseDir = ctrl->currentTab().path;
    if (commands::FileActions::isArchivePseudoPath(baseDir)) {
        QMessageBox::information(this, tr("上传"), tr("压缩包内为只读浏览，不能上传。"));
        return;
    }
    QStringList uploads;
    for (const domain::FileEntry &entry : ctrl->entries()) {
        if (!ctrl->selectedNames().contains(entry.name)) {
            continue;
        }
        uploads.append(path::child(baseDir, entry.name));
    }
    if (uploads.isEmpty()) {
        QMessageBox::information(this, tr("上传"), tr("请先选择要上传的本地文件或文件夹。"));
        return;
    }
    const quint64 requestId = remote->uploadRemote(connectionId, uploads, remoteDir);
    m_pendingRemote.insert(requestId);
}

void PaneWidget::copySelectionToOtherRemotePane()
{
    commands::PaneController *ctrl = controller();
    commands::PaneController *other = m_workspace ? m_workspace->pane(1 - m_paneIndex) : nullptr;
    commands::RemoteController *remote = remoteOf(m_workspace);
    if (!ctrl || !other || !remote || !ctrl->isRemoteTab() || !other->isRemoteTab()) {
        return;
    }
    QString sourceConnectionId;
    QString sourceCurrent;
    QString destConnectionId;
    QString destDir;
    if (!domain::parseRemoteTabPath(ctrl->currentTab().path, &sourceConnectionId, &sourceCurrent)
        || !domain::parseRemoteTabPath(other->currentTab().path, &destConnectionId, &destDir)) {
        return;
    }
    QStringList remotePaths;
    for (const QString &selected : ctrl->selectedPaths()) {
        QString conn;
        QString path;
        if (domain::parseRemoteTabPath(selected, &conn, &path) && conn == sourceConnectionId) {
            remotePaths.append(path);
        }
    }
    if (remotePaths.isEmpty()) {
        QMessageBox::information(this, tr("远程复制"), tr("请先选择要复制的远程项目。"));
        return;
    }
    const quint64 requestId =
        remote->copyRemoteEntries(sourceConnectionId, remotePaths, destConnectionId, destDir);
    m_pendingRemote.insert(requestId);
}

} // namespace ui
} // namespace miaolan
