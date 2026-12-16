#include "ui/dialogs/IndexSettingsDialog.h"

#include "commands/QuickSearchController.h"
#include "commands/RemoteController.h"
#include "domain/RemoteModels.h"

#include <QGroupBox>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>

namespace miaolan {
namespace ui {
namespace {

QString connectionLabel(const commands::RemoteController *remote, const QString &connectionId)
{
    const domain::RemoteConnection *connection =
        remote ? remote->findConnection(connectionId) : nullptr;
    return connection ? connection->name : QObject::tr("已删除的连接");
}

} // namespace

void IndexSettingsDialog::buildRemoteSection(QVBoxLayout *root)
{
    auto *group = new QGroupBox(tr("远程索引源（FTP / FTPS / SFTP / WebDAV）"), this);
    auto *layout = new QVBoxLayout(group);
    auto *hint = new QLabel(
        tr("远程目录不会自动监听变更：按下方间隔在后台自动刷新，也可点击「立即同步」手动刷新；"
           "保存配置或启动应用时也会同步一次。"),
        group);
    hint->setWordWrap(true);
    layout->addWidget(hint);

    auto *refreshRow = new QHBoxLayout();
    refreshRow->addWidget(new QLabel(tr("自动刷新间隔"), group));
    m_remoteRefreshSpin = new QSpinBox(group);
    m_remoteRefreshSpin->setRange(0, 1440);
    m_remoteRefreshSpin->setSingleStep(5);
    m_remoteRefreshSpin->setSuffix(tr(" 分钟"));
    m_remoteRefreshSpin->setSpecialValueText(tr("关闭"));
    m_remoteRefreshSpin->setToolTip(tr("0 表示关闭定时刷新；仅对已配置的远程索引源生效。"));
    m_remoteRefreshSpin->setValue(m_controller ? m_controller->remoteAutoRefreshMinutes() : 30);
    refreshRow->addWidget(m_remoteRefreshSpin);
    refreshRow->addStretch(1);
    layout->addLayout(refreshRow);

    auto *row = new QHBoxLayout();
    m_remoteList = new QListWidget(group);
    row->addWidget(m_remoteList, 1);
    auto *buttons = new QVBoxLayout();
    auto *addButton = new QPushButton(tr("添加远程…"), group);
    auto *removeButton = new QPushButton(tr("移除所选"), group);
    auto *syncButton = new QPushButton(tr("立即同步"), group);
    buttons->addWidget(addButton);
    buttons->addWidget(removeButton);
    buttons->addWidget(syncButton);
    buttons->addStretch(1);
    row->addLayout(buttons);
    layout->addLayout(row);
    root->addWidget(group, 1);

    populateRemoteList();
    connect(addButton, &QPushButton::clicked, this, &IndexSettingsDialog::addRemoteSource);
    connect(removeButton, &QPushButton::clicked, this, &IndexSettingsDialog::removeRemoteSource);
    connect(syncButton, &QPushButton::clicked, this, &IndexSettingsDialog::syncRemoteNow);

    const commands::RemoteController *remote =
        m_controller ? m_controller->remoteController() : nullptr;
    if (!remote || remote->connections().isEmpty()) {
        addButton->setEnabled(false);
        hint->setText(tr("尚未配置远程连接：请先在主窗口「工具 → 在面板中打开远程…」中添加连接。"));
    }
}

void IndexSettingsDialog::populateRemoteList()
{
    if (!m_remoteList || !m_controller) {
        return;
    }
    const commands::RemoteController *remote = m_controller->remoteController();
    const QVector<domain::RemoteIndexSource> sources = m_controller->remoteSources();
    for (const domain::RemoteIndexSource &source : sources) {
        const QString label = QStringLiteral("%1 ： %2")
                                  .arg(connectionLabel(remote, source.connectionId),
                                       source.remotePath);
        auto *item = new QListWidgetItem(label, m_remoteList);
        item->setData(Qt::UserRole, source.connectionId);
        item->setData(Qt::UserRole + 1, source.remotePath);
    }
}

void IndexSettingsDialog::addRemoteSource()
{
    commands::RemoteController *remote =
        m_controller ? m_controller->remoteController() : nullptr;
    if (!remote || remote->connections().isEmpty()) {
        QMessageBox::information(this, tr("添加远程索引源"),
                                 tr("尚未配置远程连接，请先在「工具 → 在面板中打开远程…」中添加。"));
        return;
    }
    QStringList names;
    for (const domain::RemoteConnection &connection : remote->connections()) {
        names.append(connection.name);
    }
    bool ok = false;
    const QString chosen = QInputDialog::getItem(this, tr("添加远程索引源"),
                                                 tr("选择远程连接："), names, 0, false, &ok);
    if (!ok || chosen.isEmpty()) {
        return;
    }
    const domain::RemoteConnection *connection = nullptr;
    for (const domain::RemoteConnection &candidate : remote->connections()) {
        if (candidate.name == chosen) {
            connection = &candidate;
            break;
        }
    }
    if (!connection) {
        return;
    }
    const QString pathText = QInputDialog::getText(
        this, tr("添加远程索引源"), tr("远程目录（绝对路径）："), QLineEdit::Normal,
        connection->remotePath, &ok);
    if (!ok) {
        return;
    }
    QString normalized;
    QString error;
    if (!domain::normalizeRemotePath(pathText, &normalized, &error)) {
        QMessageBox::warning(this, tr("添加远程索引源"), error);
        return;
    }
    for (int i = 0; i < m_remoteList->count(); ++i) {
        const QListWidgetItem *item = m_remoteList->item(i);
        if (item->data(Qt::UserRole).toString() == connection->id
            && item->data(Qt::UserRole + 1).toString() == normalized) {
            return;
        }
    }
    const QString label = QStringLiteral("%1 ： %2").arg(connection->name, normalized);
    auto *item = new QListWidgetItem(label, m_remoteList);
    item->setData(Qt::UserRole, connection->id);
    item->setData(Qt::UserRole + 1, normalized);
}

void IndexSettingsDialog::removeRemoteSource()
{
    if (!m_remoteList) {
        return;
    }
    const QList<QListWidgetItem *> selected = m_remoteList->selectedItems();
    for (QListWidgetItem *item : selected) {
        delete m_remoteList->takeItem(m_remoteList->row(item));
    }
}

void IndexSettingsDialog::syncRemoteNow()
{
    if (!m_controller) {
        return;
    }
    if (!applyConfig()) {
        return;
    }
    QMessageBox::information(this, tr("同步远程索引"),
                             tr("已开始同步远程索引源，进度与结果显示在检索页底栏。"));
}

QVector<domain::RemoteIndexSource> IndexSettingsDialog::currentRemoteSources() const
{
    QVector<domain::RemoteIndexSource> sources;
    if (!m_remoteList) {
        return sources;
    }
    for (int i = 0; i < m_remoteList->count(); ++i) {
        const QListWidgetItem *item = m_remoteList->item(i);
        domain::RemoteIndexSource source;
        source.connectionId = item->data(Qt::UserRole).toString();
        source.remotePath = item->data(Qt::UserRole + 1).toString();
        if (!source.connectionId.isEmpty() && !source.remotePath.isEmpty()) {
            sources.append(source);
        }
    }
    return sources;
}

} // namespace ui
} // namespace miaolan
