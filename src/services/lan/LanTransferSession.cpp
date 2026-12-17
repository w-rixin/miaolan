#include "services/lan/LanTransferSession.h"

#include <QFile>
#include <QFileInfo>
#include <QTcpSocket>
#include <QVariant>
#include <QtGlobal>

namespace miaolan {
namespace services {
namespace lan {
namespace {

constexpr qint64 kChunkSize = 64 * 1024;

} // namespace

LanTransferSession::LanTransferSession(QTcpSocket *socket, Role role, const QString &filePath,
                                       const QString &relPath, const QString &fromName,
                                       quint64 taskId, QObject *parent)
    : QObject(parent),
      m_socket(socket),
      m_role(role),
      m_taskId(taskId),
      m_filePath(filePath),
      m_relPath(relPath),
      m_peerName(fromName)
{
    m_fileName = QFileInfo(filePath).fileName();
    initCommon();
    // 发送方须等 TCP 连接建立后再发 Offer；此时 socket 尚未 connectToHost。
    if (m_socket && m_socket->state() == QAbstractSocket::ConnectedState) {
        startAsSender();
    } else if (m_socket) {
        connect(m_socket, &QTcpSocket::connected, this, &LanTransferSession::onConnected);
    } else {
        fail(QStringLiteral("无效的传输连接"));
    }
}

LanTransferSession::LanTransferSession(QTcpSocket *socket, const QString &inboxDir,
                                       quint64 taskId, QObject *parent)
    : QObject(parent),
      m_socket(socket),
      m_role(Role::Receiver),
      m_taskId(taskId),
      m_inboxDir(inboxDir)
{
    initCommon();
}

LanTransferSession::~LanTransferSession()
{
    if (m_file) {
        m_file->flush();
        delete m_file;
        m_file = nullptr;
    }
}

void LanTransferSession::initCommon()
{
    if (!m_socket) {
        return;
    }
    m_socket->setParent(this);
    connect(m_socket, &QTcpSocket::readyRead, this, &LanTransferSession::onReadyRead);
    connect(m_socket, &QTcpSocket::disconnected, this, &LanTransferSession::onDisconnected);
#if QT_VERSION >= QT_VERSION_CHECK(5, 15, 0)
    connect(m_socket, &QAbstractSocket::errorOccurred, this, &LanTransferSession::onError);
#else
    connect(m_socket, QOverload<QAbstractSocket::SocketError>::of(&QAbstractSocket::error),
            this, &LanTransferSession::onError);
#endif
}

void LanTransferSession::onConnected()
{
    if (m_role == Role::Sender && !m_finished) {
        startAsSender();
    }
}

void LanTransferSession::startAsSender()
{
    QFile source(m_filePath);
    if (!source.open(QIODevice::ReadOnly)) {
        fail(QStringLiteral("无法打开文件：%1").arg(m_filePath));
        return;
    }
    m_totalBytes = source.size();
    source.close();
    m_state = domain::LanTransferState::Transferring;
    writeFrame(offerHeader(m_fileName, m_totalBytes,
                           m_relPath.isEmpty() ? m_fileName : m_relPath, m_peerName),
               QByteArray());
    // 等接收方 Ack（可能含续传偏移）后再发首块。
}

void LanTransferSession::sendNextChunk()
{
    if (m_state != domain::LanTransferState::Transferring) {
        return;
    }
    if (!m_file) {
        m_file = new QFile(m_filePath, this);
        if (!m_file->open(QIODevice::ReadOnly)) {
            fail(QStringLiteral("无法打开文件：%1").arg(m_filePath));
            return;
        }
        if (m_resumeOffset > 0 && m_resumeOffset < m_totalBytes) {
            if (!m_file->seek(m_resumeOffset)) {
                fail(QStringLiteral("无法定位续传偏移"));
                return;
            }
            m_chunkIndex = static_cast<int>(m_resumeOffset / kChunkSize);
            m_doneBytes = m_resumeOffset;
        }
    }
    const QByteArray chunk = m_file->read(kChunkSize);
    if (chunk.isEmpty()) {
        // 全部发完，通知对端收尾。
        writeFrame(simpleHeader(FrameType::Done), QByteArray());
        return;
    }
    const quint32 crc = crc32(chunk);
    writeFrame(dataHeader(m_chunkIndex, crc), chunk);
    ++m_chunkIndex;
    m_doneBytes = m_file->pos();
    emit progress(m_taskId, qMin(m_doneBytes, m_totalBytes), m_totalBytes);
}

void LanTransferSession::writeFrame(const QJsonObject &header, const QByteArray &payload)
{
    if (!m_socket || m_socket->state() != QAbstractSocket::ConnectedState) {
        return;
    }
    const QByteArray frame = buildFrame(header, payload);
    if (frame.isEmpty()) {
        fail(QStringLiteral("构造数据帧失败"));
        return;
    }
    m_socket->write(frame);
}

void LanTransferSession::onReadyRead()
{
    if (!m_socket || m_finished) {
        return;
    }
    m_buffer.append(m_socket->readAll());
    forever {
        const LanFrame frame = readFrame(m_buffer);
        if (frame.frameSize < 0) {
            if (frame.frameSize == -2) {
                fail(QStringLiteral("收到非法数据帧"));
            }
            return;
        }
        m_buffer.remove(0, frame.frameSize);
        switch (frame.type) {
        case FrameType::Offer:
            handleOffer(frame);
            break;
        case FrameType::Ack:
            handleAck(frame);
            break;
        case FrameType::Data:
            handleData(frame);
            break;
        case FrameType::Done:
            handleDone();
            break;
        case FrameType::Cancel:
            handleCancel();
            break;
        }
        if (m_finished) {
            return;
        }
    }
}

void LanTransferSession::handleAck(const LanFrame &frame)
{
    // 接收端显式拒绝（如恶意 relPath）：透传原因并终止，不再继续发送。
    if (frame.header.contains(QStringLiteral("ok"))
        && !frame.header.value(QStringLiteral("ok")).toBool(true)) {
        const QString reason = frame.header.value(QStringLiteral("why")).toString();
        fail(reason.isEmpty() ? QStringLiteral("接收端拒绝传输") : reason);
        return;
    }
    const int seq = frame.header.value(QStringLiteral("seq")).toInt(-999);
    if (m_role == Role::Sender) {
        if (seq == -1) {
            // 首帧同意：读取接收端回传的续传偏移（0 表示从头开始）。
            m_resumeOffset = frame.header.value(QStringLiteral("off")).toVariant().toLongLong();
            if (m_resumeOffset < 0 || m_resumeOffset >= m_totalBytes) {
                m_resumeOffset = 0;
            }
            sendNextChunk();
        } else if (seq == m_chunkIndex - 1) {
            sendNextChunk();
        } else if (seq == -2) {
            finishOk(m_filePath);
        }
    } else if (m_role == Role::Receiver && seq == -2) {
        // 发送方确认我方已完成落盘。
        finishOk(m_filePath);
    }
}

void LanTransferSession::handleCancel()
{
    emit cancelled(m_taskId);
    m_state = domain::LanTransferState::Cancelled;
    m_finished = true;
    if (m_file && m_file->isOpen()) {
        m_file->close();
    }
    if (!m_partPath.isEmpty()) {
        QFile::remove(m_partPath);
        QFile::remove(m_metaPath);
    }
    if (m_socket) {
        m_socket->disconnectFromHost();
    }
    deleteLater();
}

void LanTransferSession::fail(const QString &error)
{
    if (m_finished) {
        return;
    }
    m_state = domain::LanTransferState::Failed;
    m_finished = true;
    emit failed(m_taskId, error);
    if (m_file && m_file->isOpen()) {
        m_file->flush();
        m_file->close();
    }
    // 接收端保留 .part 与 .meta，供下次连接续传；不在失败路径删除。
    if (m_socket) {
        m_socket->disconnectFromHost();
    }
    deleteLater();
}

void LanTransferSession::finishOk(const QString &localPath)
{
    if (m_finished) {
        return;
    }
    m_state = domain::LanTransferState::Done;
    m_doneBytes = m_totalBytes;
    m_finished = true;
    emit progress(m_taskId, m_doneBytes, m_totalBytes);
    emit finished(m_taskId, localPath, m_peerName);
    if (m_socket) {
        m_socket->disconnectFromHost();
    }
    deleteLater();
}

void LanTransferSession::onDisconnected()
{
    if (m_finished) {
        return;
    }
    fail(QStringLiteral("连接中断"));
}

void LanTransferSession::onError()
{
    if (m_finished || !m_socket) {
        return;
    }
    fail(m_socket->errorString());
}

void LanTransferSession::cancel()
{
    if (m_finished) {
        return;
    }
    writeFrame(simpleHeader(FrameType::Cancel), QByteArray());
    handleCancel();
}

bool LanTransferSession::isFinished() const
{
    return m_finished;
}

domain::LanDirection LanTransferSession::direction() const
{
    return m_role == Role::Sender ? domain::LanDirection::Outgoing : domain::LanDirection::Incoming;
}

} // namespace lan
} // namespace services
} // namespace miaolan
