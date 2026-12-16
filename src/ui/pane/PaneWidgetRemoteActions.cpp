#include "ui/pane/PaneWidget.h"

#include "commands/FileActions.h"
#include "commands/PaneController.h"
#include "commands/RemoteController.h"
#include "commands/WorkspaceController.h"
#include "domain/RemoteModels.h"
#include "infra/PathUtils.h"

#include <QAction>
#include <QMap>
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

bool PaneWidget::handleRemoteDrop(const QStringList &paths, const QString &targetDir)
{
    commands::RemoteController *remote = remoteOf(m_workspace);
    if (!remote) {
        return false;
    }
    bool handled = false;
    if (domain::isRemoteTabPath(targetDir)) {
        QString destConnection;
        QString destDir;
        if (!domain::parseRemoteTabPath(targetDir, &destConnection, &destDir)) {
            return true;
        }
        QStringList local;
        QMap<QString, QStringList> remoteSources;
        for (const QString &item : paths) {
            if (domain::isRemoteTabPath(item)) {
                QString srcConnection;
                QString srcPath;
                if (!domain::parseRemoteTabPath(item, &srcConnection, &srcPath)) {
                    continue;
                }
                // 拖回同一目录不做事，避免无意义的自复制。
                if (srcConnection == destConnection
                    && domain::parentRemotePath(srcPath) == destDir) {
                    continue;
                }
                remoteSources[srcConnection].append(srcPath);
                handled = true;
                continue;
            }
            if (!commands::FileActions::isArchivePseudoPath(item)) {
                local.append(item);
                handled = true;
            }
        }
        if (!local.isEmpty()) {
            m_pendingRemote.insert(remote->uploadRemote(destConnection, local, destDir));
        }
        for (auto it = remoteSources.constBegin(); it != remoteSources.constEnd(); ++it) {
            m_pendingRemote.insert(
                remote->copyRemoteEntries(it.key(), it.value(), destConnection, destDir));
        }
        if (!handled) {
            QMessageBox::information(this, tr("上传"), tr("没有可上传的本地或远程项目。"));
        }
        return true;
    }

    QMap<QString, QStringList> downloads;
    for (const QString &item : paths) {
        QString conn;
        QString remotePath;
        if (domain::isRemoteTabPath(item)
            && domain::parseRemoteTabPath(item, &conn, &remotePath)) {
            downloads[conn].append(remotePath);
        }
    }
    if (downloads.isEmpty()) {
        return false;
    }
    if (commands::FileActions::isArchivePseudoPath(targetDir)) {
        QMessageBox::information(this, tr("下载"), tr("压缩包内为只读浏览，不能写入文件。"));
        return true;
    }
    for (auto it = downloads.constBegin(); it != downloads.constEnd(); ++it) {
        m_pendingRemote.insert(remote->downloadRemote(it.key(), it.value(), targetDir));
    }
    return true;
}

void PaneWidget::showRemoteContextMenu(const QPoint &globalPos, int entryIndex)
{
    commands::PaneController *ctrl = controller();
    commands::PaneController *other = m_workspace ? m_workspace->pane(1 - m_paneIndex) : nullptr;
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
    const bool otherIsRemote = other && other->isRemoteTab();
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
        if (otherIsRemote) {
            QAction *copyAction = add(tr("复制到对面远程面板"));
            copyAction->setToolTip(other->currentTab().path);
            copyAction->setEnabled(selectedCount > 0);
            connect(copyAction, &QAction::triggered, this,
                    &PaneWidget::copySelectionToOtherRemotePane);
        }
        QAction *uploadAction = add(tr("上传文件到此目录…"));
        connect(uploadAction, &QAction::triggered, this, &PaneWidget::uploadFilesToCurrentRemote);
        QAction *uploadFolderAction = add(tr("上传文件夹到此目录…"));
        connect(uploadFolderAction, &QAction::triggered, this,
                &PaneWidget::uploadFolderToCurrentRemote);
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
        QAction *uploadFolderAction = add(tr("上传文件夹到此目录…"));
        connect(uploadFolderAction, &QAction::triggered, this,
                &PaneWidget::uploadFolderToCurrentRemote);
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
