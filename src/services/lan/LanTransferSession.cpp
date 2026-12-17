#include "services/lan/LanTransferSession.h"

#include <QDir>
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
quint64 nextTaskId()
{
    static quint64 counter = 0;
    return ++counter;
}

// 把 relPath 规整为安全的文件名（去掉目录成分与 .. 穿越）。
QString safeFileName(const QString &raw)
{
    QString name = raw;
    name.replace(QLatin1Char('\\'), QLatin1Char('/'));
    const int slash = name.lastIndexOf(QLatin1Char('/'));
    if (slash >= 0) {
        name = name.mid(slash + 1);
    }
    name = name.trimmed();
    while (name.startsWith(QStringLiteral(".."))) {
        name.remove(0, 2);
    }
    if (name.isEmpty()) {
        name = QStringLiteral("未命名文件");
    }
    return name;
}

} // namespace

LanTransferSession::LanTransferSession(QTcpSocket *socket, Role role, const QString &filePath,
                                       const QString &relPath, const QString &fromName,
                                       QObject *parent)
    : QObject(parent),
      m_socket(socket),
      m_role(role),
      m_filePath(filePath),
      m_relPath(relPath),
      m_peerName(fromName)
{
    m_taskId = nextTaskId();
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

void LanTransferSession::onConnected()
{
    if (m_role == Role::Sender && !m_finished) {
        startAsSender();
    }
}

LanTransferSession::LanTransferSession(QTcpSocket *socket, const QString &inboxDir, QObject *parent)
    : QObject(parent),
      m_socket(socket),
      m_role(Role::Receiver),
      m_inboxDir(inboxDir)
{
    m_taskId = nextTaskId();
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
    // 等接收方 Ack 后再发首块。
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

void LanTransferSession::handleOffer(const LanFrame &frame)
{
    if (m_role != Role::Receiver || m_offerReceived) {
        return;
    }
    m_offerReceived = true;
    m_fileName = safeFileName(frame.header.value(QStringLiteral("n")).toString());
    m_totalBytes = frame.header.value(QStringLiteral("s")).toVariant().toLongLong();
    m_relPath = frame.header.value(QStringLiteral("p")).toString();
    m_peerName = frame.header.value(QStringLiteral("fn")).toString();
    const QString dir = m_inboxDir.isEmpty() ? QDir::homePath() : m_inboxDir;
    QDir().mkpath(dir);
    m_filePath = uniquePath(dir, m_fileName);

    m_file = new QFile(m_filePath + QStringLiteral(".part"), this);
    if (!m_file->open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        fail(QStringLiteral("无法创建接收文件：%1").arg(m_filePath));
        return;
    }
    m_state = domain::LanTransferState::Transferring;
    writeFrame(ackHeader(-1), QByteArray()); // 同意并开始接收
}

void LanTransferSession::handleAck(const LanFrame &frame)
{
    const int seq = frame.header.value(QStringLiteral("seq")).toInt(-999);
    if (m_role == Role::Sender) {
        if (seq == -1 || seq == m_chunkIndex - 1) {
            sendNextChunk();
        } else if (seq == -2) {
            finishOk(m_filePath);
        }
    } else if (m_role == Role::Receiver && seq == -2) {
        // 发送方确认我方已完成落盘。
        finishOk(m_filePath);
    }
}

void LanTransferSession::handleData(const LanFrame &frame)
{
    if (m_role != Role::Receiver || !m_file || !m_file->isOpen()) {
        return;
    }
    const int seq = frame.header.value(QStringLiteral("seq")).toInt(-1);
    const quint32 crc = static_cast<quint32>(frame.header.value(QStringLiteral("crc")).toVariant().toULongLong());
    if (seq != m_chunkIndex) {
        fail(QStringLiteral("数据块序号不连续（期望 %1，实际 %2）").arg(m_chunkIndex).arg(seq));
        return;
    }
    if (crc32(frame.payload) != crc) {
        fail(QStringLiteral("数据块 %1 校验失败").arg(seq));
        return;
    }
    if (m_file->write(frame.payload) != frame.payload.size()) {
        fail(QStringLiteral("写入接收文件失败"));
        return;
    }
    m_doneBytes += frame.payload.size();
    ++m_chunkIndex;
    emit progress(m_taskId, m_doneBytes, m_totalBytes);
    writeFrame(ackHeader(seq), QByteArray());
}

void LanTransferSession::handleDone()
{
    if (m_role != Role::Receiver || !m_file) {
        return;
    }
    m_file->flush();
    m_file->close();
    const QString temp = m_filePath + QStringLiteral(".part");
    if (QFile::exists(m_filePath) && !QFile::remove(m_filePath)) {
        fail(QStringLiteral("无法覆盖已存在的文件"));
        return;
    }
    if (!QFile::rename(temp, m_filePath)) {
        fail(QStringLiteral("无法提交接收文件"));
        return;
    }
    writeFrame(ackHeader(-2), QByteArray());
    finishOk(m_filePath);
}

void LanTransferSession::handleCancel()
{
    emit cancelled(m_taskId);
    m_state = domain::LanTransferState::Cancelled;
    m_finished = true;
    if (m_file && m_file->isOpen()) {
        m_file->close();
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
        m_file->close();
    }
    const QString temp = m_filePath + QStringLiteral(".part");
    if (m_role == Role::Receiver && !temp.isEmpty()) {
        QFile::remove(temp);
    }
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

QString LanTransferSession::uniquePath(const QString &dir, const QString &fileName) const
{
    const QFileInfo info(fileName);
    const QString base = info.completeBaseName().isEmpty() ? QStringLiteral("文件") : info.completeBaseName();
    const QString suffix = info.suffix().isEmpty() ? QString() : QStringLiteral(".") + info.suffix();
    QString candidate = QDir(dir).filePath(base + suffix);
    int index = 1;
    while (QFile::exists(candidate) || QFile::exists(candidate + QStringLiteral(".part"))) {
        candidate = QDir(dir).filePath(QStringLiteral("%1(%2)%3").arg(base).arg(index++).arg(suffix));
    }
    return candidate;
}

} // namespace lan
} // namespace services
} // namespace miaolan
