#include "ui/dialogs/RemoteDialog.h"

#include "commands/RemoteController.h"
#include "infra/FormatUtils.h"

#include <QCheckBox>
#include <QComboBox>
#include <QLineEdit>
#include <QLabel>
#include <QListWidget>
#include <QListWidgetItem>
#include <QMessageBox>
#include <QPushButton>
#include <QSpinBox>
#include <QTreeWidget>
#include <QTreeWidgetItem>

#include <algorithm>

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

void RemoteDialog::reloadConnections(const QString &selectId)
{
    if (!m_connectionList) {
        return;
    }
    m_connectionList->clear();
    if (m_controller) {
        const QList<domain::RemoteConnection> &connections = m_controller->connections();
        for (const domain::RemoteConnection &connection : connections) {
            auto *item = new QListWidgetItem(connection.name, m_connectionList);
            item->setData(Qt::UserRole, connection.id);
            item->setToolTip(QStringLiteral("%1://%2@%3:%4%5")
                                 .arg(domain::remoteProtocolKey(connection.protocol),
                                      connection.username, connection.host)
                                 .arg(connection.port)
                                 .arg(connection.remotePath));
            if (connection.id == selectId) {
                m_connectionList->setCurrentItem(item);
            }
        }
    }
    updateActions();
}

void RemoteDialog::fillForm(const domain::RemoteConnection *connection)
{
    if (!connection) {
        m_nameEdit->clear();
        m_protocolCombo->setCurrentIndex(0);
        m_hostEdit->clear();
        m_portSpin->setValue(0);
        m_userEdit->clear();
        m_passwordEdit->clear();
        m_passwordEdit->setPlaceholderText(QString());
        m_rememberCheck->setChecked(true);
        m_encodingCombo->setCurrentIndex(0);
        m_remotePathEdit->setText(QStringLiteral("/"));
        return;
    }
    m_nameEdit->setText(connection->name);
    const int protocolIndex =
        m_protocolCombo->findData(static_cast<int>(connection->protocol));
    m_protocolCombo->setCurrentIndex(protocolIndex >= 0 ? protocolIndex : 0);
    m_hostEdit->setText(connection->host);
    m_portSpin->setValue(connection->port);
    m_userEdit->setText(connection->username);
    m_passwordEdit->clear();
    const bool hasPassword =
        m_controller && !m_controller->passwordFor(connection->id).isEmpty();
    m_passwordEdit->setPlaceholderText(hasPassword ? tr("已保存（留空保持不变）") : QString());
    m_rememberCheck->setChecked(hasPassword);
    const int encodingIndex = m_encodingCombo->findData(connection->encoding);
    m_encodingCombo->setCurrentIndex(encodingIndex >= 0 ? encodingIndex : 0);
    m_remotePathEdit->setText(connection->remotePath);
    updateActions();
}

domain::RemoteConnection RemoteDialog::formConnection() const
{
    domain::RemoteConnection connection;
    connection.id = selectedConnectionId();
    connection.name = m_nameEdit->text();
    connection.protocol = static_cast<domain::RemoteProtocol>(m_protocolCombo->currentData().toInt());
    connection.host = m_hostEdit->text();
    connection.port = m_portSpin->value();
    connection.username = m_userEdit->text();
    connection.remotePath = m_remotePathEdit->text();
    connection.encoding = m_encodingCombo->currentData().toString();
    return connection;
}

void RemoteDialog::fillEntries(const QVector<domain::RemoteEntry> &entries)
{
    m_tree->clear();
    QVector<domain::RemoteEntry> sorted = entries;
    std::sort(sorted.begin(), sorted.end(),
              [](const domain::RemoteEntry &a, const domain::RemoteEntry &b) {
                  if (a.isDir != b.isDir) {
                      return a.isDir;
                  }
                  return QString::localeAwareCompare(a.name, b.name) < 0;
              });
    for (const domain::RemoteEntry &entry : sorted) {
        auto *item = new QTreeWidgetItem(m_tree);
        item->setText(0, entry.name);
        item->setText(1, entry.isDir ? QStringLiteral("-") : infra::formatByteSize(entry.size));
        item->setText(2, entry.isDir ? QStringLiteral("-")
                                     : infra::formatModifiedTime(entry.mtime));
        item->setText(3, entry.isDir ? tr("文件夹") : tr("文件"));
        item->setData(0, Qt::UserRole, entry.isDir);
    }
    updateActions();
}

QString RemoteDialog::selectedConnectionId() const
{
    if (!m_connectionList) {
        return QString();
    }
    const QListWidgetItem *item = m_connectionList->currentItem();
    if (!item || !item->isSelected()) {
        return QString();
    }
    return item->data(Qt::UserRole).toString();
}

QString RemoteDialog::browseConnectionId() const
{
    if (!m_activeConnectionId.isEmpty()) {
        return m_activeConnectionId;
    }
    return selectedConnectionId();
}

void RemoteDialog::updateActions()
{
    const bool hasController = m_controller != nullptr;
    const bool hasSelected = !selectedConnectionId().isEmpty();
    const bool browsing = !m_activeConnectionId.isEmpty() && !m_currentPath.isEmpty();
    if (m_saveButton) {
        m_saveButton->setEnabled(hasController);
    }
    if (m_deleteButton) {
        m_deleteButton->setEnabled(hasController && hasSelected && !m_busy);
    }
    if (m_goButton) {
        m_goButton->setEnabled(hasController && hasSelected && !m_busy);
    }
    if (m_upButton) {
        m_upButton->setEnabled(hasController && browsing && m_currentPath != QStringLiteral("/")
                               && !m_busy);
    }
    if (m_refreshButton) {
        m_refreshButton->setEnabled(hasController && !browseConnectionId().isEmpty() && !m_busy);
    }
    if (m_downloadButton) {
        m_downloadButton->setEnabled(hasController && browsing && !m_busy
                                     && m_tree->selectedItems().size() > 0);
    }
    if (m_uploadButton) {
        m_uploadButton->setEnabled(hasController && browsing && !m_busy);
    }
    const int selectedCount = m_tree ? m_tree->selectedItems().size() : 0;
    const bool canOperate = hasController && browsing && !m_busy;
    if (m_makeDirButton) {
        m_makeDirButton->setEnabled(canOperate);
    }
    if (m_renameButton) {
        m_renameButton->setEnabled(canOperate && selectedCount == 1);
    }
    if (m_deleteEntryButton) {
        m_deleteEntryButton->setEnabled(canOperate && selectedCount > 0);
    }
}

void RemoteDialog::setStatus(const QString &text)
{
    if (m_statusLabel) {
        m_statusLabel->setText(text);
    }
}

} // namespace ui
} // namespace miaolan
