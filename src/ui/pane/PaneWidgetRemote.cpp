#include "ui/pane/PaneWidget.h"

#include "commands/FileActions.h"
#include "commands/PaneController.h"
#include "commands/RemoteController.h"
#include "commands/WorkspaceController.h"
#include "domain/RemoteModels.h"
#include "infra/PathUtils.h"

#include <QAction>
#include <QFileDialog>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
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

} // namespace

void PaneWidget::onRemoteTransferFinished(quint64 requestId, const QString &connectionId,
                                          const QString &message, bool ok, const QString &error)
{
    Q_UNUSED(connectionId);
    if (!m_pendingRemote.remove(requestId)) {
        return;
    }
    if (ok) {
        QMessageBox::information(this, tr("远程操作"),
                                 message.isEmpty() ? tr("操作完成") : message);
    } else {
        const QString text = error.isEmpty() ? message : error;
        QMessageBox::warning(this, tr("远程操作失败"),
                             text.isEmpty() ? tr("远程操作失败") : text);
    }
    if (!m_workspace) {
        return;
    }
    for (int i = 0; i < 2; ++i) {
        commands::PaneController *pane = m_workspace->pane(i);
        if (pane && (pane->isRemoteTab() || ok)) {
            pane->refresh();
        }
    }
}

void PaneWidget::onRemoteTransferProgress(quint64 requestId, const QString &connectionId,
                                          const QString &label, qint64 done, qint64 total)
{
    Q_UNUSED(connectionId);
    if (!m_pendingRemote.contains(requestId) || !m_statusLabel) {
        return;
    }
    QString percent;
    if (total > 0) {
        const qint64 value = qBound<qint64>(0, done * 100 / total, 100);
        percent = QStringLiteral(" %1%").arg(value);
    }
    m_statusLabel->setText(tr("传输中：%1%2").arg(label, percent));
}

void PaneWidget::downloadRemoteNames(const QStringList &names, const QString &localDir)
{
    commands::PaneController *ctrl = controller();
    commands::RemoteController *remote = remoteOf(m_workspace);
    if (!ctrl || !remote || !ctrl->isRemoteTab()) {
        return;
    }
    QString connectionId;
    QString currentPath;
    if (!domain::parseRemoteTabPath(ctrl->currentTab().path, &connectionId, &currentPath)) {
        return;
    }
    QStringList remotePaths;
    for (const domain::FileEntry &entry : ctrl->entries()) {
        if (!names.contains(entry.name)) {
            continue;
        }
        const QString path = domain::joinRemotePath(currentPath, entry.name);
        if (!path.isEmpty()) {
            remotePaths.append(path);
        }
    }
    if (remotePaths.isEmpty()) {
        QMessageBox::information(this, tr("下载"), tr("请先选择要下载的文件或文件夹。"));
        return;
    }
    const quint64 requestId = remote->downloadRemote(connectionId, remotePaths, localDir);
    m_pendingRemote.insert(requestId);
}

void PaneWidget::activateRemoteEntry(const domain::FileEntry &entry)
{
    commands::PaneController *ctrl = controller();
    if (!ctrl) {
        return;
    }
    if (entry.isDir) {
        ctrl->openPath(path::child(ctrl->currentTab().path, entry.name));
        return;
    }
    downloadRemoteNames(QStringList{entry.name}, localDownloadDirFor(m_workspace, m_paneIndex));
}

void PaneWidget::openRemoteSelection()
{
    commands::PaneController *ctrl = controller();
    if (!ctrl || !ctrl->isRemoteTab()) {
        return;
    }
    const QStringList selected = ctrl->selectedPaths();
    if (selected.isEmpty()) {
        QMessageBox::information(this, tr("打开"), tr("请先选择要打开的项目。"));
        return;
    }
    if (selected.size() == 1) {
        const QString name = path::displayName(selected.first());
        for (const domain::FileEntry &entry : ctrl->entries()) {
            if (entry.name != name) {
                continue;
            }
            if (entry.isDir) {
                ctrl->openPath(selected.first());
                return;
            }
            break;
        }
    }
    QStringList names;
    names.reserve(selected.size());
    for (const QString &item : selected) {
        names.append(path::displayName(item));
    }
    downloadRemoteNames(names, localDownloadDirFor(m_workspace, m_paneIndex));
}

void PaneWidget::newRemoteFolder()
{
    commands::PaneController *ctrl = controller();
    commands::RemoteController *remote = remoteOf(m_workspace);
    if (!ctrl || !remote || !ctrl->isRemoteTab()) {
        return;
    }
    QString connectionId;
    QString currentPath;
    if (!domain::parseRemoteTabPath(ctrl->currentTab().path, &connectionId, &currentPath)) {
        return;
    }
    bool accepted = false;
    const QString name = QInputDialog::getText(this, tr("新建文件夹"), tr("名称："),
                                               QLineEdit::Normal, tr("新建文件夹"), &accepted);
    if (!accepted || name.trimmed().isEmpty()) {
        return;
    }
    const quint64 requestId =
        remote->makeRemoteDirectory(connectionId, currentPath, name.trimmed());
    m_pendingRemote.insert(requestId);
}

void PaneWidget::renameRemoteSelection()
{
    commands::PaneController *ctrl = controller();
    commands::RemoteController *remote = remoteOf(m_workspace);
    if (!ctrl || !remote || !ctrl->isRemoteTab()) {
        return;
    }
    const QStringList selected = ctrl->selectedPaths();
    if (selected.size() != 1) {
        QMessageBox::information(this, tr("重命名"), tr("一次只能重命名一个项目。"));
        return;
    }
    QString connectionId;
    QString remotePath;
    if (!domain::parseRemoteTabPath(selected.first(), &connectionId, &remotePath)) {
        return;
    }
    const QString oldName = path::displayName(selected.first());
    bool accepted = false;
    const QString newName = QInputDialog::getText(this, tr("重命名"), tr("新名称："),
                                                  QLineEdit::Normal, oldName, &accepted);
    const QString cleaned = newName.trimmed();
    if (!accepted || cleaned.isEmpty() || cleaned == oldName) {
        return;
    }
    const quint64 requestId = remote->renameRemoteEntry(connectionId, remotePath, cleaned);
    m_pendingRemote.insert(requestId);
}

void PaneWidget::deleteRemoteSelection()
{
    commands::PaneController *ctrl = controller();
    commands::RemoteController *remote = remoteOf(m_workspace);
    if (!ctrl || !remote || !ctrl->isRemoteTab()) {
        return;
    }
    const QStringList selectedNames = ctrl->selectedNames();
    if (selectedNames.isEmpty()) {
        QMessageBox::information(this, tr("删除"), tr("请先选择要删除的项目。"));
        return;
    }
    QString connectionId;
    QString currentPath;
    if (!domain::parseRemoteTabPath(ctrl->currentTab().path, &connectionId, &currentPath)) {
        return;
    }
    QStringList filePaths;
    QStringList dirPaths;
    for (const domain::FileEntry &entry : ctrl->entries()) {
        if (!selectedNames.contains(entry.name)) {
            continue;
        }
        const QString path = domain::joinRemotePath(currentPath, entry.name);
        if (path.isEmpty()) {
            continue;
        }
        if (entry.isDir) {
            dirPaths.append(path);
        } else {
            filePaths.append(path);
        }
    }
    const int total = filePaths.size() + dirPaths.size();
    if (total == 0) {
        return;
    }
    const QMessageBox::StandardButton answer = QMessageBox::warning(
        this, tr("删除远程项目"),
        tr("确定永久删除远程选中的 %1 个项目吗？\n远程删除不可恢复，文件夹仅能删除空目录。")
            .arg(total),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (answer != QMessageBox::Yes) {
        return;
    }
    const quint64 requestId = remote->deleteRemoteEntries(connectionId, filePaths, dirPaths);
    m_pendingRemote.insert(requestId);
}

} // namespace ui
} // namespace miaolan
