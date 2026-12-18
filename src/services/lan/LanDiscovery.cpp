#include "services/lan/LanDiscovery.h"

#include "domain/LanModels.h"

#include <QDateTime>
#include <QHostAddress>
#include <QNetworkAddressEntry>
#include <QNetworkInterface>
#include <QUdpSocket>
#include <QTimer>

#include <algorithm>

namespace miaolan {
namespace services {
namespace lan {
namespace {

constexpr int kHeartbeatMs = 3000;
constexpr int kTimeoutMs = 12000;

} // namespace

LanDiscovery::LanDiscovery(const QString &deviceId, const QString &name, const QString &userName,
                           const QString &host, quint16 tcpPort, QObject *parent)
    : QObject(parent),
      m_deviceId(deviceId),
      m_name(name),
      m_userName(userName),
      m_host(host),
      m_tcpPort(tcpPort)
{
}

void LanDiscovery::setIdentity(const QString &name, const QString &userName)
{
    if (m_name == name && m_userName == userName) {
        return;
    }
    m_name = name;
    m_userName = userName;
    // 立即广播一次，对方无需等下一个 3 秒心跳即可看到新用户名。
    broadcastHello();
}

LanDiscovery::~LanDiscovery()
{
    stop();
}

QVector<QHostAddress> LanDiscovery::broadcastTargets() const
{
    QVector<QHostAddress> targets;
    const auto interfaces = QNetworkInterface::allInterfaces();
    for (const QNetworkInterface &iface : interfaces) {
        if (!(iface.flags() & QNetworkInterface::IsUp) ||
            (iface.flags() & QNetworkInterface::IsLoopBack)) {
            continue;
        }
        const auto entries = iface.addressEntries();
        for (const QNetworkAddressEntry &entry : entries) {
            const QHostAddress broadcast = entry.broadcast();
            if (!broadcast.isNull() && broadcast != QHostAddress::Broadcast &&
                !targets.contains(broadcast)) {
                targets.append(broadcast);
            }
        }
    }
    // 无条件广播地址兜底（部分系统网卡未报 broadcast）。
    if (!targets.contains(QHostAddress::Broadcast)) {
        targets.append(QHostAddress::Broadcast);
    }
    return targets;
}

bool LanDiscovery::start(quint16 udpPort, QString *error)
{
    if (m_running) {
        return true;
    }
    m_udpPort = udpPort;
    m_socket = new QUdpSocket(this);
    if (!m_socket->bind(QHostAddress::Any, udpPort,
                        QUdpSocket::ShareAddress | QUdpSocket::ReuseAddressHint)) {
        if (error) {
            *error = QStringLiteral("无法绑定发现端口 %1：%2").arg(udpPort).arg(m_socket->errorString());
        }
        m_socket->deleteLater();
        m_socket = nullptr;
        return false;
    }
    connect(m_socket, &QUdpSocket::readyRead, this, &LanDiscovery::readDatagrams);

    m_heartbeat = new QTimer(this);
    m_heartbeat->setInterval(kHeartbeatMs);
    connect(m_heartbeat, &QTimer::timeout, this, &LanDiscovery::broadcastHello);
    m_timeout = new QTimer(this);
    m_timeout->setInterval(1000);
    connect(m_timeout, &QTimer::timeout, this, &LanDiscovery::checkTimeout);

    m_running = true;
    broadcastHello();
    m_heartbeat->start();
    m_timeout->start();
    return true;
}

void LanDiscovery::stop()
{
    if (!m_running) {
        return;
    }
    m_running = false;
    if (m_heartbeat) {
        m_heartbeat->stop();
    }
    if (m_timeout) {
        m_timeout->stop();
    }
    if (m_socket) {
        m_socket->close();
        m_socket->deleteLater();
        m_socket = nullptr;
    }
}

void LanDiscovery::broadcastHello()
{
    if (!m_socket || !m_running) {
        return;
    }
    domain::LanPeer self;
    self.deviceId = m_deviceId;
    self.name = m_name;
    self.userName = m_userName;
    self.host = m_host;
    self.tcpPort = m_tcpPort;
    const QByteArray datagram = domain::lanPeerToJson(self).toUtf8();
    const auto targets = broadcastTargets();
    for (const QHostAddress &address : targets) {
        m_socket->writeDatagram(datagram, address, m_udpPort);
    }
}

void LanDiscovery::readDatagrams()
{
    if (!m_socket) {
        return;
    }
    while (m_socket->hasPendingDatagrams()) {
        QHostAddress sender;
        const qint64 size = m_socket->pendingDatagramSize();
        if (size <= 0 || size > 64 * 1024) {
            char discard;
            m_socket->readDatagram(&discard, 1, &sender, nullptr);
            continue;
        }
        QByteArray buffer(static_cast<int>(size), Qt::Uninitialized);
        quint16 senderPort = 0;
        m_socket->readDatagram(buffer.data(), buffer.size(), &sender, &senderPort);
        Q_UNUSED(senderPort);

        domain::LanPeer peer;
        if (!domain::lanPeerFromJson(QString::fromUtf8(buffer), &peer)) {
            continue;
        }
        if (peer.deviceId == m_deviceId) {
            continue; // 忽略自己的心跳
        }
        // 以来源 IP 为准，不信任载荷里的 IP。
        peer.address = sender.toString();
        peer.lastSeen = QDateTime::currentMSecsSinceEpoch();
        peer.online = true;

        const bool changed = !m_peers.contains(peer.deviceId) ||
                             m_peers.value(peer.deviceId).name != peer.name ||
                             m_peers.value(peer.deviceId).userName != peer.userName ||
                             m_peers.value(peer.deviceId).address != peer.address ||
                             m_peers.value(peer.deviceId).tcpPort != peer.tcpPort ||
                             !m_peers.value(peer.deviceId).online;
        m_peers.insert(peer.deviceId, peer);
        if (changed) {
            emit peersChanged();
        }
    }
}

void LanDiscovery::checkTimeout()
{
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    bool changed = false;
    for (auto it = m_peers.begin(); it != m_peers.end(); ++it) {
        if (it.value().online && now - it.value().lastSeen > kTimeoutMs) {
            it.value().online = false;
            changed = true;
        }
    }
    if (changed) {
        emit peersChanged();
    }
}

QVector<domain::LanPeer> LanDiscovery::peers() const
{
    QVector<domain::LanPeer> result;
    result.reserve(m_peers.size());
    for (auto it = m_peers.constBegin(); it != m_peers.constEnd(); ++it) {
        result.append(it.value());
    }
    std::sort(result.begin(), result.end(), [](const domain::LanPeer &a, const domain::LanPeer &b) {
        if (a.online != b.online) {
            return a.online;
        }
        const QString left = domain::lanPeerDisplayName(a);
        const QString right = domain::lanPeerDisplayName(b);
        return left.localeAwareCompare(right) < 0;
    });
    return result;
}

bool LanDiscovery::findPeer(const QString &deviceId, domain::LanPeer *peer) const
{
    auto it = m_peers.constFind(deviceId);
    if (it == m_peers.constEnd()) {
        return false;
    }
    if (peer) {
        *peer = it.value();
    }
    return true;
}

} // namespace lan
} // namespace services
} // namespace miaolan
