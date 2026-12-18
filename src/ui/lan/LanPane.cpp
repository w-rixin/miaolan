#include "ui/lan/LanPane.h"

#include "commands/FileActions.h"
#include "commands/LanController.h"
#include "domain/LanModels.h"
#include "infra/FormatUtils.h"
#include "ui/lan/LanDropZone.h"
#include "ui/lan/LanInboxList.h"

#include <QDesktopServices>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QListWidgetItem>
#include <QMenu>
#include <QPushButton>
#include <QSplitter>
#include <QUrl>
#include <QVBoxLayout>

namespace miaolan {
namespace ui {

LanPane::LanPane(QWidget *parent)
    : QWidget(parent)
{
    // 方案B：左侧设备列（同主侧边栏宽度），右侧上下分为发送区与接收区。
    auto *root = new QHBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    auto *peerColumn = new QVBoxLayout();
    peerColumn->setContentsMargins(4, 4, 2, 4);
    peerColumn->setSpacing(4);
    auto *peerTitle = new QLabel(tr("在线设备"), this);
    peerTitle->setObjectName(QStringLiteral("lanSectionTitle"));
    peerColumn->addWidget(peerTitle);
    m_peerList = new QListWidget(this);
    m_peerList->setObjectName(QStringLiteral("lanPeerList"));
    m_peerList->setToolTip(tr("单击选中，双击可把待发文件发给该设备"));
    connect(m_peerList, &QListWidget::itemDoubleClicked, this, &LanPane::onPeerDoubleClicked);
    peerColumn->addWidget(m_peerList, 1);
    auto *peerWidget = new QWidget(this);
    peerWidget->setLayout(peerColumn);
    peerWidget->setFixedWidth(160);
    root->addWidget(peerWidget);

    auto *rightColumn = new QVBoxLayout();
    rightColumn->setContentsMargins(2, 4, 4, 4);
    rightColumn->setSpacing(4);
    m_status = new QLabel(tr("局域网快传：发现即可发送（无需配对）"), this);
    m_status->setWordWrap(true);
    rightColumn->addWidget(m_status);

    auto *splitter = new QSplitter(Qt::Vertical, this);
    // 上：发送区（拖入 + 发送按钮 + 发送任务）。
    auto *sendWidget = new QWidget(splitter);
    auto *sendLayout = new QVBoxLayout(sendWidget);
    sendLayout->setContentsMargins(0, 0, 0, 0);
    sendLayout->setSpacing(4);
    auto *sendTitle = new QLabel(tr("发送"), sendWidget);
    sendTitle->setObjectName(QStringLiteral("lanSectionTitle"));
    sendLayout->addWidget(sendTitle);
    m_dropZone = new LanDropZone(sendWidget);
    sendLayout->addWidget(m_dropZone);
    connect(m_dropZone, &LanDropZone::sendRequested, this, &LanPane::onSendRequested);
    m_outgoingList = new LanInboxList(sendWidget);
    m_outgoingList->setObjectName(QStringLiteral("lanOutgoingList"));
    m_outgoingList->setToolTip(tr("发送任务：右键可取消或重试"));
    m_outgoingList->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(m_outgoingList, &QListWidget::customContextMenuRequested, this,
            &LanPane::onTransferContextMenu);
    sendLayout->addWidget(m_outgoingList, 1);
    splitter->addWidget(sendWidget);

    // 下：接收区（接收任务列表，完成的条目可拖出归档）。
    auto *recvWidget = new QWidget(splitter);
    auto *recvLayout = new QVBoxLayout(recvWidget);
    recvLayout->setContentsMargins(0, 0, 0, 0);
    recvLayout->setSpacing(4);
    auto *recvTitle = new QLabel(tr("接收"), recvWidget);
    recvTitle->setObjectName(QStringLiteral("lanSectionTitle"));
    recvLayout->addWidget(recvTitle);
    m_incomingList = new LanInboxList(recvWidget);
    m_incomingList->setObjectName(QStringLiteral("lanIncomingList"));
    m_incomingList->setToolTip(tr("接收任务：完成的条目可拖入文件栏归档"));
    m_incomingList->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(m_incomingList, &QListWidget::customContextMenuRequested, this,
            &LanPane::onTransferContextMenu);
    recvLayout->addWidget(m_incomingList, 1);
    m_openInboxButton = new QPushButton(tr("打开接收箱"), recvWidget);
    connect(m_openInboxButton, &QPushButton::clicked, this, &LanPane::onOpenInbox);
    recvLayout->addWidget(m_openInboxButton);
    splitter->addWidget(recvWidget);
    splitter->setStretchFactor(0, 1);
    splitter->setStretchFactor(1, 1);
    rightColumn->addWidget(splitter, 1);

    auto *rightWidget = new QWidget(this);
    rightWidget->setLayout(rightColumn);
    root->addWidget(rightWidget, 1);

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
        const QString displayName = domain::lanPeerDisplayName(peer);
        const QString label = peer.online
                                  ? tr("%1  —  %2").arg(displayName).arg(peer.address)
                                  : tr("%1  —  离线").arg(displayName);
        item->setText(label);
        item->setToolTip(tr("用户名：%1\n设备昵称：%2\n主机名：%3\nIP：%4")
                             .arg(peer.userName.isEmpty() ? tr("未设置") : peer.userName)
                             .arg(peer.name)
                             .arg(peer.host)
                             .arg(peer.address));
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

void LanPane::fillTransferList(LanInboxList *list, bool incoming)
{
    if (!list || !m_controller) {
        return;
    }
    const QListWidgetItem *selected = list->currentItem();
    const quint64 selectedId = selected ? selected->data(Qt::UserRole).toULongLong() : 0;
    list->clear();
    const QVector<domain::LanTransfer> tasks = m_controller->tasks();
    for (const domain::LanTransfer &item : tasks) {
        const bool received = item.direction == domain::LanDirection::Incoming;
        if (received != incoming) {
            continue;
        }
        auto *row = new QListWidgetItem(list);
        row->setData(Qt::UserRole, item.id);
        if (received && item.state == domain::LanTransferState::Done
            && commands::FileActions::inspect(item.filePath).exists) {
            // 完成的接收条目携带本地路径，供拖拽归档到另一栏。
            row->setData(Qt::UserRole + 1, item.filePath);
        }
        const QString state = domain::lanTransferStateTitle(item.state);
        int percent = 0;
        if (item.totalBytes > 0) {
            percent = static_cast<int>(item.doneBytes * 100 / item.totalBytes);
        }
        QString detail = tr("%1 → %2  %3%%  %4")
                             .arg(item.fileName, item.peerName)
                             .arg(percent)
                             .arg(state);
        if (item.state == domain::LanTransferState::Transferring && item.speedBps > 0) {
            detail += tr("  ·  %1/s").arg(infra::formatByteSize(item.speedBps));
            if (item.doneBytes < item.totalBytes) {
                const qint64 seconds = (item.totalBytes - item.doneBytes) / item.speedBps;
                detail += tr("  剩余 %1 秒").arg(seconds);
            }
        }
        row->setText(detail);
        row->setToolTip(item.error.isEmpty()
                            ? item.filePath
                            : QStringLiteral("%1\n%2").arg(item.filePath, item.error));
        if (item.id == selectedId) {
            list->setCurrentItem(row);
        }
    }
}

void LanPane::refreshTransfers(const domain::LanTransfer &task)
{
    fillTransferList(m_outgoingList, false);
    fillTransferList(m_incomingList, true);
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
