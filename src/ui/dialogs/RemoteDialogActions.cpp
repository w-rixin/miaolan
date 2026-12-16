#include "ui/dialogs/RemoteDialog.h"

#include "commands/RemoteController.h"

#include <QCheckBox>
#include <QComboBox>
#include <QFileDialog>
#include <QInputDialog>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QSpinBox>
#include <QTreeWidget>
#include <QTreeWidgetItem>

namespace miaolan {
namespace ui {

void RemoteDialog::startList(const QString &connectionId, const QString &path)
{
    if (!m_controller) {
        return;
    }
    if (connectionId.isEmpty()) {
        QMessageBox::information(this, tr("远程连接"), tr("请先在左侧选择或保存一个连接。"));
        return;
    }
    const QString wanted = path.trimmed().isEmpty() ? QStringLiteral("/") : path.trimmed();
    m_pendingListId = m_controller->listRemote(connectionId, wanted);
    setStatus(tr("正在读取 %1 …").arg(wanted));
    updateActions();
}

void RemoteDialog::onGo()
{
    startList(selectedConnectionId(), m_pathEdit->text());
}

void RemoteDialog::onUp()
{
    if (m_activeConnectionId.isEmpty()) {
        return;
    }
    const QString base =
        m_currentPath.isEmpty() ? QStringLiteral("/") : m_currentPath;
    const QString target = domain::parentRemotePath(base);
    m_pathEdit->setText(target);
    startList(m_activeConnectionId, target);
}

void RemoteDialog::onRefresh()
{
    const QString id = browseConnectionId();
    if (id.isEmpty()) {
        return;
    }
    const QString path = m_currentPath.isEmpty() ? m_pathEdit->text() : m_currentPath;
    startList(id, path);
}

void RemoteDialog::onEntryActivated(QTreeWidgetItem *item, int column)
{
    Q_UNUSED(column);
    if (!item || m_activeConnectionId.isEmpty()) {
        return;
    }
    if (!item->data(0, Qt::UserRole).toBool()) {
        return;
    }
    const QString target = domain::joinRemotePath(m_currentPath, item->text(0));
    if (target.isEmpty()) {
        return;
    }
    m_pathEdit->setText(target);
    startList(m_activeConnectionId, target);
}

void RemoteDialog::onDownload()
{
    if (!m_controller) {
        return;
    }
    if (m_activeConnectionId.isEmpty() || m_currentPath.isEmpty()) {
        QMessageBox::information(this, tr("下载"), tr("请先连接并打开一个远程目录。"));
        return;
    }
    QStringList remotePaths;
    const QList<QTreeWidgetItem *> selected = m_tree->selectedItems();
    for (QTreeWidgetItem *item : selected) {
        if (item->data(0, Qt::UserRole).toBool()) {
            continue;
        }
        const QString path = domain::joinRemotePath(m_currentPath, item->text(0));
        if (!path.isEmpty()) {
            remotePaths.append(path);
        }
    }
    if (remotePaths.isEmpty()) {
        QMessageBox::information(this, tr("下载"),
                                 tr("请选择要下载的文件（目录请进入后选择其中的文件）。"));
        return;
    }
    m_pendingTransferId =
        m_controller->downloadRemote(m_activeConnectionId, remotePaths, m_localDir);
    setStatus(tr("正在下载 %1 个文件…").arg(remotePaths.size()));
    updateActions();
}

void RemoteDialog::onUpload()
{
    if (!m_controller) {
        return;
    }
    if (m_activeConnectionId.isEmpty() || m_currentPath.isEmpty()) {
        QMessageBox::information(this, tr("上传"), tr("请先连接并打开一个远程目录。"));
        return;
    }
    const QStringList files =
        QFileDialog::getOpenFileNames(this, tr("选择要上传的文件"), m_localDir);
    if (files.isEmpty()) {
        return;
    }
    m_pendingTransferId =
        m_controller->uploadRemote(m_activeConnectionId, files, m_currentPath);
    setStatus(tr("正在上传 %1 个文件…").arg(files.size()));
    updateActions();
}

void RemoteDialog::onMakeDirectory()
{
    if (!m_controller) {
        return;
    }
    if (m_activeConnectionId.isEmpty() || m_currentPath.isEmpty()) {
        QMessageBox::information(this, tr("新建文件夹"), tr("请先连接并打开一个远程目录。"));
        return;
    }
    bool ok = false;
    const QString name =
        QInputDialog::getText(this, tr("新建远程文件夹"), tr("文件夹名称："), QLineEdit::Normal,
                              QString(), &ok)
            .trimmed();
    if (!ok || name.isEmpty()) {
        return;
    }
    m_pendingTransferId = m_controller->makeRemoteDirectory(m_activeConnectionId, m_currentPath, name);
    setStatus(tr("正在新建文件夹…"));
    updateActions();
}

void RemoteDialog::onRename()
{
    if (!m_controller) {
        return;
    }
    if (m_activeConnectionId.isEmpty() || m_currentPath.isEmpty()) {
        QMessageBox::information(this, tr("重命名"), tr("请先连接并打开一个远程目录。"));
        return;
    }
    const QList<QTreeWidgetItem *> selected = m_tree->selectedItems();
    if (selected.size() != 1) {
        QMessageBox::information(this, tr("重命名"), tr("请选择一个要重命名的项目。"));
        return;
    }
    const QString oldName = selected.at(0)->text(0);
    const QString path = domain::joinRemotePath(m_currentPath, oldName);
    if (path.isEmpty()) {
        return;
    }
    bool ok = false;
    const QString newName =
        QInputDialog::getText(this, tr("重命名远程项目"), tr("新名称："), QLineEdit::Normal,
                              oldName, &ok)
            .trimmed();
    if (!ok || newName.isEmpty() || newName == oldName) {
        return;
    }
    m_pendingTransferId = m_controller->renameRemoteEntry(m_activeConnectionId, path, newName);
    setStatus(tr("正在重命名…"));
    updateActions();
}

void RemoteDialog::onDelete()
{
    if (!m_controller) {
        return;
    }
    if (m_activeConnectionId.isEmpty() || m_currentPath.isEmpty()) {
        QMessageBox::information(this, tr("删除"), tr("请先连接并打开一个远程目录。"));
        return;
    }
    QStringList files;
    QStringList dirs;
    const QList<QTreeWidgetItem *> selected = m_tree->selectedItems();
    for (QTreeWidgetItem *item : selected) {
        const QString path = domain::joinRemotePath(m_currentPath, item->text(0));
        if (path.isEmpty()) {
            continue;
        }
        if (item->data(0, Qt::UserRole).toBool()) {
            dirs.append(path);
        } else {
            files.append(path);
        }
    }
    if (files.isEmpty() && dirs.isEmpty()) {
        QMessageBox::information(this, tr("删除"), tr("请选择要删除的远程项目。"));
        return;
    }
    QString question = tr("确定删除选中的 %1 个远程项目？此操作不可撤销。")
                           .arg(files.size() + dirs.size());
    if (!dirs.isEmpty()) {
        question += tr("\n其中文件夹只能删除空文件夹。");
    }
    if (QMessageBox::question(this, tr("删除远程项目"), question) != QMessageBox::Yes) {
        return;
    }
    m_pendingTransferId =
        m_controller->deleteRemoteEntries(m_activeConnectionId, files, dirs);
    setStatus(tr("正在删除 %1 项…").arg(files.size() + dirs.size()));
    updateActions();
}

void RemoteDialog::onListFinished(quint64 requestId, const QString &connectionId,
                                  const QString &remotePath,
                                  const QVector<domain::RemoteEntry> &entries, bool ok,
                                  const QString &error)
{
    if (requestId != m_pendingListId) {
        return;
    }
    if (!ok) {
        setStatus(tr("读取失败：%1").arg(error));
        QMessageBox::warning(this, tr("读取远程目录失败"),
                             error.isEmpty() ? tr("无法读取远程目录") : error);
        updateActions();
        return;
    }
    m_activeConnectionId = connectionId;
    m_currentPath = remotePath;
    m_pathEdit->setText(remotePath);
    fillEntries(entries);
    setStatus(tr("%1：共 %2 项").arg(remotePath).arg(entries.size()));
    updateActions();
}

void RemoteDialog::onTransferFinished(quint64 requestId, const QString &connectionId,
                                      const QString &message, bool ok, const QString &error)
{
    if (requestId != m_pendingTransferId) {
        return;
    }
    setStatus(message);
    if (ok) {
        QMessageBox::information(this, tr("操作完成"), message);
    } else {
        QMessageBox::warning(this, tr("操作失败"), error.isEmpty() ? message : error);
    }
    if (ok && !m_activeConnectionId.isEmpty() && connectionId == m_activeConnectionId) {
        onRefresh();
    }
    updateActions();
}

void RemoteDialog::onBusyChanged(bool busy)
{
    m_busy = busy;
    updateActions();
}

} // namespace ui
} // namespace miaolan
