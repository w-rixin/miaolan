#include "services/lan/LanTransferManager.h"

#include "services/lan/LanProtocol.h"
#include "services/lan/LanTransferSession.h"

#include <QDir>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QHostAddress>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTimer>

namespace miaolan {
namespace services {
namespace lan {
namespace {

constexpr int kMaxSendRetries = 3;
constexpr int kRetryDelayMs = 1200;

} // namespace

LanTransferManager::LanTransferManager(const QString &deviceId, const QString &name,
                                       const QString &inboxDir, QObject *parent)
    : QObject(parent),
      m_deviceId(deviceId),
      m_name(name),
      m_inboxDir(inboxDir)
{
}

LanTransferManager::~LanTransferManager()
{
    stop();
}

bool LanTransferManager::start(quint16 tcpPort, QString *error)
{
    if (m_running) {
        return true;
    }
    m_tcpPort = tcpPort;
    m_server = new QTcpServer(this);
    if (!m_server->listen(QHostAddress::Any, tcpPort)) {
        if (error) {
            *error = QStringLiteral("无法监听传输端口 %1：%2").arg(tcpPort).arg(m_server->errorString());
        }
        m_server->deleteLater();
        m_server = nullptr;
        return false;
    }
    connect(m_server, &QTcpServer::newConnection, this, &LanTransferManager::onNewConnection);
    m_running = true;
    return true;
}

void LanTransferManager::stop()
{
    ++m_generation;
    m_pending.clear();
    m_pendingInfo.clear();
    m_failedInfo.clear();
    m_speedSamples.clear();
    if (!m_running) {
        return;
    }
    m_running = false;
    m_activeOutgoing = 0;
    if (m_server) {
        m_server->close();
        m_server->deleteLater();
        m_server = nullptr;
    }
    const auto sessions = m_sessions.values();
    for (LanTransferSession *session : sessions) {
        if (session) {
            session->cancel();
        }
    }
}

void LanTransferManager::setMaxConcurrent(int value)
{
    m_maxConcurrent = value < 1 ? 1 : (value > 8 ? 8 : value);
    pumpQueue();
}

void LanTransferManager::onNewConnection()
{
    if (!m_server) {
        return;
    }
    while (m_server->hasPendingConnections()) {
        QTcpSocket *socket = m_server->nextPendingConnection();
        if (!socket) {
            continue;
        }
        const quint64 taskId = nextLanTaskId();
        LanTransferSession *session = new LanTransferSession(
            socket, m_inboxDir.isEmpty() ? QDir::homePath() : m_inboxDir, taskId, this);
        track(session, QString(), QString(), QString());
    }
}

quint64 LanTransferManager::sendFile(const QString &address, quint16 port,
                                     const QString &filePath, const QString &peerName,
                                     const QString &relPath)
{
    if (!m_running) {
        emit errorOccurred(QStringLiteral("传输服务未启动"));
        return 0;
    }
    if (!QFileInfo::exists(filePath)) {
        emit errorOccurred(QStringLiteral("待发送文件不存在：%1").arg(filePath));
        return 0;
    }
    const QString finalRel = relPath.isEmpty() ? QFileInfo(filePath).fileName() : relPath;

    // 入队即建任务（等待中），UI 立即可见，返回稳定任务 ID。
    const quint64 taskId = nextLanTaskId();
    domain::LanTransfer task;
    task.id = taskId;
    task.direction = domain::LanDirection::Outgoing;
    task.state = domain::LanTransferState::Queued;
    task.peerName = peerName;
    task.fileName = QFileInfo(filePath).fileName();
    task.totalBytes = QFileInfo(filePath).size();
    task.filePath = filePath;
    m_tasks.insert(taskId, task);
    emit transferChanged(task);

    PendingSend pending;
    pending.address = address;
    pending.port = port;
    pending.filePath = filePath;
    pending.relPath = finalRel;
    pending.peerName = peerName;
    pending.taskId = taskId;
    m_pending.append(pending);
    m_pendingInfo.insert(taskId, pending);

    pumpQueue();
    return taskId;
}

void LanTransferManager::pumpQueue()
{
    while (m_running && m_activeOutgoing < m_maxConcurrent && !m_pending.isEmpty()) {
        const PendingSend pending = m_pending.takeFirst();
        QTcpSocket *socket = new QTcpSocket(this);
        LanTransferSession *session =
            new LanTransferSession(socket, LanTransferSession::Role::Sender,
                                   pending.filePath, pending.relPath, m_name,
                                   pending.taskId, this);
        ++m_activeOutgoing;
        track(session, pending.peerName, pending.relPath, pending.filePath);
        socket->connectToHost(QHostAddress(pending.address), pending.port);
    }
}

void LanTransferManager::track(LanTransferSession *session, const QString &peerName,
                               const QString &relPath, const QString &filePath)
{
    if (!session) {
        return;
    }
    m_sessions.insert(session->taskId(), session);

    domain::LanTransfer *task = findTask(session->taskId());
    if (!task) {
        domain::LanTransfer created;
        created.id = session->taskId();
        created.direction = session->direction();
        created.state = domain::LanTransferState::Queued;
        created.peerName = peerName.isEmpty() ? session->peerName() : peerName;
        created.fileName = session->fileName();
        created.totalBytes = session->totalBytes();
        if (session->direction() == domain::LanDirection::Outgoing) {
            created.filePath = filePath;
        }
        m_tasks.insert(created.id, created);
        emit transferChanged(created);
    } else if (session->direction() == domain::LanDirection::Incoming) {
        task->fileName = session->fileName();
    }

    connect(session, &LanTransferSession::progress, this,
            &LanTransferManager::onSessionProgress);
    connect(session, &LanTransferSession::finished, this,
            &LanTransferManager::onSessionFinished);
    connect(session, &LanTransferSession::failed, this,
            &LanTransferManager::onSessionFailed);
    connect(session, &LanTransferSession::cancelled, this,
            &LanTransferManager::onSessionCancelled);
    const quint64 sessionId = session->taskId();
    connect(session, &LanTransferSession::destroyed, this, [this, sessionId]() {
        m_sessions.remove(sessionId);
    });
    Q_UNUSED(relPath)
}

void LanTransferManager::releaseSlot(quint64 taskId)
{
    domain::LanTransfer *task = findTask(taskId);
    if (task && task->direction == domain::LanDirection::Outgoing && m_activeOutgoing > 0) {
        --m_activeOutgoing;
    }
    pumpQueue();
}

domain::LanTransfer *LanTransferManager::findTask(quint64 taskId)
{
    auto it = m_tasks.find(taskId);
    return it == m_tasks.end() ? nullptr : &it.value();
}

bool LanTransferManager::retryTransfer(quint64 taskId)
{
    domain::LanTransfer *task = findTask(taskId);
    if (!m_running || !task || task->direction != domain::LanDirection::Outgoing
        || task->state != domain::LanTransferState::Failed) {
        return false;
    }
    auto failed = m_failedInfo.find(taskId);
    if (failed == m_failedInfo.end()) {
        return false;
    }
    PendingSend retry = failed.value();
    retry.retryCount = 0;
    task->state = domain::LanTransferState::Queued;
    task->error.clear();
    task->speedBps = 0;
    emit transferChanged(*task);
    m_pendingInfo.insert(taskId, retry);
    m_failedInfo.remove(taskId);
    m_pending.append(retry);
    pumpQueue();
    return true;
}

void LanTransferManager::onSessionProgress(quint64 taskId, qint64 done, qint64 total)
{
    domain::LanTransfer *task = findTask(taskId);
    if (!task) {
        return;
    }
    // 速度采样：用单调时钟计算相邻两次进度的字节增量，平滑掉 TCP 分块抖动。
    static QElapsedTimer clock;
    if (!clock.isValid()) {
        clock.start();
    }
    const qint64 now = clock.elapsed();
    SpeedSample sample = m_speedSamples.value(taskId);
    if (sample.msecs > 0 && now > sample.msecs) {
        const qint64 deltaBytes = qMax<qint64>(0, done - sample.done);
        const qint64 deltaMs = qMin<qint64>(now - sample.msecs, 2000);
        task->speedBps = deltaBytes * 1000 / qMax<qint64>(1, deltaMs);
    }
    sample.done = done;
    sample.msecs = now;
    m_speedSamples.insert(taskId, sample);
    task->state = domain::LanTransferState::Transferring;
    task->doneBytes = done;
    task->totalBytes = total;
    emit transferChanged(*task);
}

void LanTransferManager::onSessionFinished(quint64 taskId, const QString &localPath,
                                           const QString &peerName)
{
    domain::LanTransfer *task = findTask(taskId);
    if (!task) {
        releaseSlot(taskId);
        return;
    }
    m_pendingInfo.remove(taskId);
    m_failedInfo.remove(taskId);
    m_speedSamples.remove(taskId);
    task->state = domain::LanTransferState::Done;
    task->doneBytes = task->totalBytes;
    task->filePath = localPath;
    if (!peerName.isEmpty()) {
        task->peerName = peerName;
    }
    emit transferChanged(*task);
    if (task->direction == domain::LanDirection::Incoming) {
        emit fileReceived(localPath, task->peerName);
    }
    releaseSlot(taskId);
}

void LanTransferManager::onSessionFailed(quint64 taskId, const QString &error)
{
    domain::LanTransfer *task = findTask(taskId);
    if (!task) {
        releaseSlot(taskId);
        return;
    }
    // 发送失败且仍有重试次数：保留任务与 .part，延时重连由接收端回传偏移续传。
    auto info = m_pendingInfo.find(taskId);
    if (task->direction == domain::LanDirection::Outgoing &&
        info != m_pendingInfo.end() && info.value().retryCount < kMaxSendRetries) {
        PendingSend retry = info.value();
        ++retry.retryCount;
        info.value() = retry;
        task->state = domain::LanTransferState::Queued;
        task->error = QStringLiteral("连接中断，准备续传（第 %1 次）").arg(retry.retryCount);
        emit transferChanged(*task);
        const int generation = m_generation;
        QTimer::singleShot(kRetryDelayMs, this, [this, retry, generation]() {
            if (generation != m_generation || !m_running) {
                return;
            }
            m_pending.append(retry);
            pumpQueue();
        });
    } else {
        // 仅发送任务保留重连参数，供 UI 手动重试；接收失败由发送端重连驱动。
        if (info != m_pendingInfo.end()) {
            m_failedInfo.insert(taskId, info.value());
        }
        m_pendingInfo.remove(taskId);
        m_speedSamples.remove(taskId);
        task->state = domain::LanTransferState::Failed;
        task->error = error;
        task->speedBps = 0;
        emit transferChanged(*task);
    }
    releaseSlot(taskId);
}

void LanTransferManager::onSessionCancelled(quint64 taskId)
{
    domain::LanTransfer *task = findTask(taskId);
    if (!task) {
        releaseSlot(taskId);
        return;
    }
    m_pendingInfo.remove(taskId);
    m_failedInfo.remove(taskId);
    m_speedSamples.remove(taskId);
    task->state = domain::LanTransferState::Cancelled;
    emit transferChanged(*task);
    releaseSlot(taskId);
}

QVector<domain::LanTransfer> LanTransferManager::tasks() const
{
    QVector<domain::LanTransfer> result;
    result.reserve(m_tasks.size());
    for (auto it = m_tasks.constBegin(); it != m_tasks.constEnd(); ++it) {
        result.append(it.value());
    }
    return result;
}

void LanTransferManager::cancelAll()
{
    // 先清空队列并标记等待任务，避免 cancel→releaseSlot→pumpQueue 又启动新任务。
    ++m_generation;
    m_pending.clear();
    m_pendingInfo.clear();
    m_failedInfo.clear();
    for (auto it = m_tasks.begin(); it != m_tasks.end(); ++it) {
        if (it.value().state == domain::LanTransferState::Queued) {
            it.value().state = domain::LanTransferState::Cancelled;
            emit transferChanged(it.value());
        }
    }
    const auto sessions = m_sessions.values();
    for (LanTransferSession *session : sessions) {
        if (session) {
            session->cancel();
        }
    }
}

} // namespace lan
} // namespace services
} // namespace miaolan
