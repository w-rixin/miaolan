#pragma once

#include "domain/LanModels.h"

#include <QHash>
#include <QObject>
#include <QString>
#include <QVector>
#include <QtGlobal>

class QHostAddress;
class QUdpSocket;
class QTimer;

namespace miaolan {
namespace services {
namespace lan {

// 局域网设备发现：每 3 秒 UDP 广播心跳，12 秒无心跳标记离线。
// 局域网即信任边界：收到心跳即纳入设备列表，无 PIN、无配对、无信任审批。
// 以报文来源 IP 为准记录地址，不信任载荷里的 IP（防伪造）。
class LanDiscovery : public QObject
{
    Q_OBJECT

public:
    explicit LanDiscovery(const QString &deviceId, const QString &name, const QString &userName,
                          const QString &host, quint16 tcpPort, QObject *parent = nullptr);
    ~LanDiscovery() override;

    // 修改本机设备昵称/用户名后立即广播一次并覆盖后续心跳，无需重启发现服务。
    void setIdentity(const QString &name, const QString &userName);

    bool start(quint16 udpPort, QString *error = nullptr);
    void stop();
    bool isRunning() const { return m_running; }
    quint16 udpPort() const { return m_udpPort; }

    QVector<domain::LanPeer> peers() const;
    // 按 deviceId 查找在线设备；找到返回 true。
    bool findPeer(const QString &deviceId, domain::LanPeer *peer) const;

signals:
    void peersChanged();

private slots:
    void broadcastHello();
    void readDatagrams();
    void checkTimeout();

private:
    QVector<QHostAddress> broadcastTargets() const;

    QString m_deviceId;
    QString m_name;
    QString m_userName;
    QString m_host;
    quint16 m_tcpPort = 0;
    quint16 m_udpPort = 0;
    bool m_running = false;
    QUdpSocket *m_socket = nullptr;
    QTimer *m_heartbeat = nullptr;
    QTimer *m_timeout = nullptr;
    QHash<QString, domain::LanPeer> m_peers; // key=deviceId
};

} // namespace lan
} // namespace services
} // namespace miaolan
