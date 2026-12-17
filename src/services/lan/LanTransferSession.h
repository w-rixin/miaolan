#pragma once

#include "domain/LanModels.h"
#include "services/lan/LanProtocol.h"

#include <QByteArray>
#include <QObject>
#include <QString>
#include <QtGlobal>

class QFile;
class QTcpSocket;

namespace miaolan {
namespace services {
namespace lan {

// 单条 TCP 连接上的传输状态机。一个会话只传一个文件，传完即结束。
// 发送方：connect → Offer → (Ack/续传偏移) → Data* → (Ack per chunk) → Done。
// 接收方：accept → (Offer) → Ack(可含续传偏移) → (Data* → Ack) → (Done) → 原子落盘。
// 断点续传：接收端把未完成内容写入 <目标>.part 并记 <目标>.part.meta（逻辑键+偏移），
// 连接中断时保留；同一逻辑文件重连后由接收端回传偏移，发送端从该偏移续发。
class LanTransferSession : public QObject
{
    Q_OBJECT

public:
    enum class Role { Sender, Receiver };

    // sender：socket 需已连接；filePath 为待发送文件；relPath 为接收端子路径；fromName 为本机昵称。
    LanTransferSession(QTcpSocket *socket, Role role, const QString &filePath,
                       const QString &relPath, const QString &fromName,
                       quint64 taskId, QObject *parent = nullptr);
    // receiver：socket 需已 accept；inboxDir 为接收箱根目录。
    LanTransferSession(QTcpSocket *socket, const QString &inboxDir, quint64 taskId,
                       QObject *parent = nullptr);
    ~LanTransferSession() override;

    quint64 taskId() const { return m_taskId; }
    domain::LanDirection direction() const;
    QString peerName() const { return m_peerName; }
    QString fileName() const { return m_fileName; }
    qint64 totalBytes() const { return m_totalBytes; }
    qint64 doneBytes() const { return m_doneBytes; }
    domain::LanTransferState state() const { return m_state; }
    bool isFinished() const;
    void cancel();

signals:
    void progress(quint64 taskId, qint64 done, qint64 total);
    void finished(quint64 taskId, const QString &localPath, const QString &peerName);
    void failed(quint64 taskId, const QString &error);
    void cancelled(quint64 taskId);

private slots:
    void onConnected();
    void onReadyRead();
    void onDisconnected();
    void onError();

private:
    void initCommon();
    void startAsSender();
    void sendNextChunk();
    void writeFrame(const QJsonObject &header, const QByteArray &payload);
    void handleAck(const LanFrame &frame);
    void handleCancel();
    void fail(const QString &error);
    void finishOk(const QString &localPath);

    // 接收端（LanTransferSessionReceiver.cpp）
    void handleOffer(const LanFrame &frame);
    void handleData(const LanFrame &frame);
    void handleDone();
    void prepareReceiverTarget(qint64 *resumeOut);
    void writeResumeMeta(qint64 offset);

    QTcpSocket *m_socket = nullptr;
    Role m_role = Role::Sender;
    quint64 m_taskId = 0;
    QString m_filePath;   // sender 源文件 / receiver 目标文件（去重后）
    QString m_partPath;   // receiver 临时文件路径
    QString m_metaPath;   // receiver 续传元数据路径
    QString m_relPath;
    QString m_inboxDir;
    QString m_peerName;
    QString m_fileName;
    qint64 m_totalBytes = 0;
    qint64 m_doneBytes = 0;
    qint64 m_resumeOffset = 0; // sender 从该偏移续发
    int m_chunkIndex = 0;
    QByteArray m_buffer;
    bool m_offerReceived = false;
    QFile *m_file = nullptr;
    domain::LanTransferState m_state = domain::LanTransferState::Queued;
    bool m_finished = false;
};

} // namespace lan
} // namespace services
} // namespace miaolan
