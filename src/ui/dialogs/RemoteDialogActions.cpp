#include "ui/dialogs/RemoteDialog.h"

#include "commands/RemoteController.h"

#include <QCheckBox>
#include <QComboBox>
#include <QFileDialog>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QSpinBox>
#include <QTreeWidget>
#include <QTreeWidgetItem>

namespace miaolan {
namespace ui {

void RemoteDialog::onConnectionSelected(int row)
{
    if (!m_controller || row < 0) {
        fillForm(nullptr);
    } else {
        fillForm(m_controller->findConnection(selectedConnectionId()));
    }
    updateActions();
}

void RemoteDialog::onNewConnection()
{
    if (m_connectionList) {
        m_connectionList->setCurrentRow(-1);
        m_connectionList->clearSelection();
    }
    fillForm(nullptr);
    if (m_nameEdit) {
        m_nameEdit->setFocus();
    }
    updateActions();
}

void RemoteDialog::onSaveConnection()
{
    if (!m_controller) {
        return;
    }
    const QString editingId = selectedConnectionId();
    const domain::RemoteConnection connection = formConnection();
    const bool remember = m_rememberCheck->isChecked();
    const QString password = m_passwordEdit->text();
    QString error;
    const bool ok = editingId.isEmpty()
                        ? m_controller->addConnection(connection,
                                                      remember ? password : QString(), &error)
                        : m_controller->updateConnection(connection, password, remember, &error);
    if (!ok) {
        QMessageBox::warning(this, tr("保存连接失败"),
                             error.isEmpty() ? tr("无法保存远程连接") : error);
        return;
    }
    const QString wantedName = connection.name.trimmed();
    QString selectId = editingId;
    if (selectId.isEmpty()) {
        const QList<domain::RemoteConnection> &connections = m_controller->connections();
        for (const domain::RemoteConnection &item : connections) {
            if (item.name == wantedName) {
                selectId = item.id;
            }
        }
    }
    reloadConnections(selectId);
    fillForm(m_controller->findConnection(selectId));
    setStatus(tr("已保存连接：%1").arg(wantedName));
}

void RemoteDialog::onDeleteConnection()
{
    if (!m_controller) {
        return;
    }
    const QString id = selectedConnectionId();
    if (id.isEmpty()) {
        return;
    }
    const domain::RemoteConnection *connection = m_controller->findConnection(id);
    const QString name = connection ? connection->name : id;
    if (QMessageBox::question(this, tr("删除连接"),
                              tr("确定删除远程连接「%1」及其保存的密码？").arg(name))
        != QMessageBox::Yes) {
        return;
    }
    QString error;
    if (!m_controller->removeConnection(id, &error)) {
        QMessageBox::warning(this, tr("删除连接失败"),
                             error.isEmpty() ? tr("无法删除远程连接") : error);
        return;
    }
    if (m_activeConnectionId == id) {
        m_activeConnectionId.clear();
        m_currentPath.clear();
        m_tree->clear();
        m_pathEdit->setText(QStringLiteral("/"));
    }
    reloadConnections();
    fillForm(nullptr);
    setStatus(tr("已删除连接：%1").arg(name));
}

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
        QMessageBox::information(this, tr("传输完成"), message);
    } else {
        QMessageBox::warning(this, tr("传输失败"), error.isEmpty() ? message : error);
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
