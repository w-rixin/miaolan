#include "ui/lan/LanPane.h"

#include "commands/LanController.h"
#include "domain/LanModels.h"
#include "ui/lan/LanDropZone.h"

#include <QDesktopServices>
#include <QLabel>
#include <QListWidget>
#include <QListWidgetItem>
#include <QPushButton>
#include <QSplitter>
#include <QUrl>
#include <QVBoxLayout>

namespace miaolan {
namespace ui {

LanPane::LanPane(QWidget *parent)
    : QWidget(parent)
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(6, 6, 6, 6);
    layout->setSpacing(6);

    m_status = new QLabel(tr("局域网快传：发现即可发送（无需配对）"), this);
    m_status->setWordWrap(true);
    layout->addWidget(m_status);

    auto *splitter = new QSplitter(Qt::Vertical, this);

    m_peerList = new QListWidget(splitter);
    m_peerList->setObjectName(QStringLiteral("lanPeerList"));
    m_peerList->setToolTip(tr("在线设备：单击选中，双击直接发送待发文件"));
    connect(m_peerList, &QListWidget::itemDoubleClicked, this, &LanPane::onPeerDoubleClicked);
    splitter->addWidget(m_peerList);

    m_dropZone = new LanDropZone(splitter);
    splitter->addWidget(m_dropZone);
    connect(m_dropZone, &LanDropZone::sendRequested, this, &LanPane::onSendRequested);

    m_transferList = new QListWidget(splitter);
    m_transferList->setObjectName(QStringLiteral("lanTransferList"));
    splitter->addWidget(m_transferList);
    splitter->setStretchFactor(0, 2);
    splitter->setStretchFactor(1, 2);
    splitter->setStretchFactor(2, 3);
    layout->addWidget(splitter, 1);

    m_openInboxButton = new QPushButton(tr("打开接收箱"), this);
    connect(m_openInboxButton, &QPushButton::clicked, this, &LanPane::onOpenInbox);
    layout->addWidget(m_openInboxButton);

    connect(m_dropZone, &LanDropZone::pathsDropped, this,
            [this](const QStringList &) { m_status->setText(tr("已选择待发文件，选设备后点「发送」")); });
}

void LanPane::setController(commands::LanController *controller)
{
    m_controller = controller;
    if (!m_controller) {
        return;
    }
    connect(m_controller, &commands::LanController::peersChanged, this, &LanPane::refreshPeers);
    connect(m_controller, &commands::LanController::transferChanged, this,
            [this](const domain::LanTransfer &task) { refreshTransfers(task); });
    refreshPeers();
}

QString LanPane::selectedPeerId() const
{
    QListWidgetItem *item = m_peerList ? m_peerList->currentItem() : nullptr;
    return item ? item->data(Qt::UserRole).toString() : QString();
}

void LanPane::refreshPeers()
{
    if (!m_controller) {
        return;
    }
    const QVector<domain::LanPeer> peers = m_controller->peers();
    const QString previous = selectedPeerId();
    m_peerList->clear();
    int onlineCount = 0;
    for (const domain::LanPeer &peer : peers) {
        auto *item = new QListWidgetItem(m_peerList);
        item->setData(Qt::UserRole, peer.deviceId);
        const QString label = peer.online
                                  ? tr("%1  —  %2").arg(peer.name).arg(peer.address)
                                  : tr("%1  —  离线").arg(peer.name);
        item->setText(label);
        if (peer.online) {
            ++onlineCount;
        }
    }
    // 尽量保留原选中项。
    if (!previous.isEmpty()) {
        for (int i = 0; i < m_peerList->count(); ++i) {
            if (m_peerList->item(i)->data(Qt::UserRole).toString() == previous) {
                m_peerList->setCurrentRow(i);
                break;
            }
        }
    }
    m_status->setText(tr("在线设备 %1 台 · 接收箱：%2").arg(onlineCount).arg(m_controller->inboxDir()));
}

void LanPane::onSendRequested()
{
    if (!m_controller) {
        return;
    }
    const QString peerId = selectedPeerId();
    if (peerId.isEmpty()) {
        emit notify(tr("请先在设备列表选中一个在线设备"));
        return;
    }
    if (m_dropZone->paths().isEmpty()) {
        emit notify(tr("请先拖入要发送的文件或文件夹"));
        return;
    }
    QString error;
    const int count = m_controller->sendFiles(peerId, m_dropZone->paths(), &error);
    if (count <= 0) {
        emit notify(error.isEmpty() ? tr("发送失败") : error);
        return;
    }
    emit notify(tr("已开始发送 %1 项").arg(count));
    m_dropZone->clear();
}

void LanPane::onPeerDoubleClicked(QListWidgetItem *item)
{
    if (item && !m_dropZone->paths().isEmpty()) {
        onSendRequested();
    }
}

void LanPane::refreshTransfers(const domain::LanTransfer &task)
{
    if (!m_controller) {
        return;
    }
    // 全量重建保证顺序与状态一致；条目量小（单文件直传 M1），成本可接受。
    m_transferList->clear();
    const QVector<domain::LanTransfer> tasks = m_controller->tasks();
    for (const domain::LanTransfer &item : tasks) {
        auto *row = new QListWidgetItem(m_transferList);
        row->setData(Qt::UserRole, item.id);
        const QString direction = domain::lanDirectionTitle(item.direction);
        const QString state = domain::lanTransferStateTitle(item.state);
        int percent = 0;
        if (item.totalBytes > 0) {
            percent = static_cast<int>(item.doneBytes * 100 / item.totalBytes);
        }
        row->setText(tr("[%1] %2 → %3  %4%  %5").arg(direction, item.fileName, item.peerName)
                         .arg(percent).arg(state));
    }
    Q_UNUSED(task);
}

void LanPane::onOpenInbox()
{
    if (!m_controller) {
        return;
    }
    QDesktopServices::openUrl(QUrl::fromLocalFile(m_controller->inboxDir()));
}

} // namespace ui
} // namespace miaolan
