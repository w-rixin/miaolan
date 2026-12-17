#include "services/lan/LanTransferManager.h"

#include "services/lan/LanTransferSession.h"

#include <QDir>
#include <QHostAddress>
#include <QTcpServer>
#include <QTcpSocket>

namespace miaolan {
namespace services {
namespace lan {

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
    if (!m_running) {
        return;
    }
    m_running = false;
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
        LanTransferSession *session =
            new LanTransferSession(socket, m_inboxDir.isEmpty() ? QDir::homePath() : m_inboxDir, this);
        track(session);
    }
}

quint64 LanTransferManager::sendFile(const QString &address, quint16 port,
                                     const QString &filePath, const QString &peerName)
{
    if (!m_running) {
        emit errorOccurred(QStringLiteral("传输服务未启动"));
        return 0;
    }
    QTcpSocket *socket = new QTcpSocket(this);
    LanTransferSession *session = new LanTransferSession(
        socket, LanTransferSession::Role::Sender, filePath, QString(), m_name, this);
    track(session);
    // 覆盖为对端昵称，便于任务列表展示。
    domain::LanTransfer *task = findTask(session->taskId());
    if (task) {
        task->peerName = peerName;
    }
    socket->connectToHost(QHostAddress(address), port);
    if (socket->state() == QAbstractSocket::UnconnectedState) {
        session->fail(QStringLiteral("无法连接对端 %1:%2").arg(address).arg(port));
    }
    return session->taskId();
}

void LanTransferManager::track(LanTransferSession *session)
{
    if (!session) {
        return;
    }
    m_sessions.insert(session->taskId(), session);
    domain::LanTransfer task;
    task.id = session->taskId();
    task.direction = session->direction();
    task.state = domain::LanTransferState::Queued;
    task.peerName = session->peerName();
    task.fileName = session->fileName();
    task.totalBytes = session->totalBytes();
    task.filePath = QString();
    m_tasks.insert(task.id, task);
    emit transferChanged(task);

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
}

domain::LanTransfer *LanTransferManager::findTask(quint64 taskId)
{
    auto it = m_tasks.find(taskId);
    return it == m_tasks.end() ? nullptr : &it.value();
}

void LanTransferManager::onSessionProgress(quint64 taskId, qint64 done, qint64 total)
{
    domain::LanTransfer *task = findTask(taskId);
    if (!task) {
        return;
    }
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
        return;
    }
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
}

void LanTransferManager::onSessionFailed(quint64 taskId, const QString &error)
{
    domain::LanTransfer *task = findTask(taskId);
    if (!task) {
        return;
    }
    task->state = domain::LanTransferState::Failed;
    task->error = error;
    emit transferChanged(*task);
}

void LanTransferManager::onSessionCancelled(quint64 taskId)
{
    domain::LanTransfer *task = findTask(taskId);
    if (!task) {
        return;
    }
    task->state = domain::LanTransferState::Cancelled;
    emit transferChanged(*task);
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
