#pragma once

#include <QByteArray>
#include <QJsonObject>
#include <QString>
#include <QtGlobal>

namespace miaolan {
namespace services {
namespace lan {

// 长度前缀帧协议：MLN1(4) + headerLen(4,BE) + payloadLen(4,BE) + JSON header + payload。
// 纯协议工具，无网络依赖，便于单测；header 里的 type/crc/seq 均为整数。

namespace frame {
constexpr int kMagicSize = 4;
constexpr int kLengthSize = 4;
constexpr int kFixedSize = kMagicSize + kLengthSize * 2; // 12
constexpr int kMaxHeader = 16 * 1024;
constexpr int kMaxPayload = 256 * 1024;
} // namespace frame

// 帧类型（写入 JSON header 的 "t" 字段）。
enum class FrameType {
    Offer = 1,  // 发送方：声明一个文件（name/size/relPath）
    Data = 2,   // 数据块（seq 序号，payload 为块内容，crc 为块校验）
    Ack = 3,    // 接收方确认（seq 或 ok）
    Done = 4,   // 发送方：全部块已发完
    Cancel = 5, // 任一方取消
};

// 标准 CRC32（IEEE 802.3），用于块校验。
quint32 crc32(const QByteArray &data);

// 进程内单调递增的传输任务 ID（发送端与管理器共用，避免 ID 冲突）。
quint64 nextLanTaskId();

// 组装一帧：header 会被注入 "t"（若调用方已设置则保留）。失败返回空字节数组。
QByteArray buildFrame(const QJsonObject &header, const QByteArray &payload);

// 解析结果：frameSize<0 表示缓冲区不足一帧；>=0 为一帧总长。
struct LanFrame {
    FrameType type = FrameType::Cancel;
    QJsonObject header;
    QByteArray payload;
    int frameSize = -1;
};

// 从缓冲区起始处解析一帧；不修改 buffer。头部非法/超长时 frameSize 置为 -2。
LanFrame readFrame(const QByteArray &buffer);

// 便捷构造头。
QJsonObject offerHeader(const QString &name, qint64 size, const QString &relPath,
                        const QString &fromName = QString());
QJsonObject dataHeader(int seq, quint32 crc);
QJsonObject ackHeader(int seq);
QJsonObject ackHeader(bool ok, const QString &reason);
QJsonObject simpleHeader(FrameType type);

// 接收方在校验失败/连接恢复时回传续传偏移：Ack + "off" 字节偏移（从头续传时为 0）。
QJsonObject ackResumeHeader(qint64 offset);

} // namespace lan
} // namespace services
} // namespace miaolan
