#pragma once

#include <QJsonObject>
#include <QMetaType>
#include <QString>
#include <QVector>
#include <QtGlobal>

namespace miaolan {
namespace domain {

// 局域网快传：在线设备、传输方向与状态，均为纯数据，供服务层与 UI 共用。

// 传输方向：发送（本机 → 对端）、接收（对端 → 本机）。
enum class LanDirection { Outgoing = 0, Incoming = 1 };

// 单条传输的生命周期状态。
enum class LanTransferState {
    Queued = 0,      // 已入队，等待连接
    Transferring,    // 正在传输
    Done,            // 完成（校验通过）
    Failed,          // 失败（网络中断/校验失败/被拒）
    Cancelled,       // 用户取消
};

QString lanDirectionTitle(LanDirection direction);
QString lanTransferStateTitle(LanTransferState state);

// 在线设备（发现层产出）。deviceId 为持久化 UUID，仅用于去重与标识，不做信任判定。
struct LanPeer {
    QString deviceId;
    QString name;        // 设备昵称（未设置用户名时展示）
    QString userName;    // 本机自定义用户名（对方设备优先展示）
    QString host;        // 主机名
    QString address;     // 报文来源 IP（不信任载荷里的 IP）
    quint16 tcpPort = 0; // 对端 TCP 监听端口
    qint64 lastSeen = 0; // 最近心跳时间（msecsSinceEpoch）
    bool online = true;

    bool isValid() const { return !deviceId.isEmpty() && !address.isEmpty(); }
};

// 单条传输任务（发送与接收共用）。
struct LanTransfer {
    quint64 id = 0;
    LanDirection direction = LanDirection::Outgoing;
    LanTransferState state = LanTransferState::Queued;
    QString peerId;       // 对端 deviceId
    QString peerName;     // 对端昵称（展示用）
    QString filePath;     // 本机路径：发送为源文件，接收为落盘目标
    QString fileName;     // 展示文件名
    qint64 totalBytes = 0;
    qint64 doneBytes = 0;
    qint64 speedBps = 0;  // 实时速度（字节/秒），由传输管理器按进度采样计算
    QString error;        // 失败原因（state=Failed 时有效）
};

QString lanPeerToJson(const LanPeer &peer);
bool lanPeerFromJson(const QString &json, LanPeer *peer);
// 展示名：优先用对方自定义用户名，未设置时回退到设备昵称。
QString lanPeerDisplayName(const LanPeer &peer);

} // namespace domain
} // namespace miaolan

Q_DECLARE_METATYPE(miaolan::domain::LanPeer)
Q_DECLARE_METATYPE(miaolan::domain::LanTransfer)
