#pragma once

#include "domain/LanModels.h"

#include <QHash>
#include <QObject>
#include <QString>
#include <QVector>
#include <QtGlobal>

class QTcpServer;

namespace miaolan {
namespace services {
namespace lan {

class LanTransferSession;

// 局域网传输管理器：监听 TCP 端口接收文件，并主动连接对端发送文件。
// 每条传输由一个 LanTransferSession 承担，管理器负责生命周期与对外任务视图。
class LanTransferManager : public QObject
{
    Q_OBJECT

public:
    explicit LanTransferManager(const QString &deviceId, const QString &name,
                                const QString &inboxDir, QObject *parent = nullptr);
    ~LanTransferManager() override;

    bool start(quint16 tcpPort, QString *error = nullptr);
    void stop();
    bool isRunning() const { return m_running; }
    quint16 tcpPort() const { return m_tcpPort; }
    QString inboxDir() const { return m_inboxDir; }
    void setInboxDir(const QString &dir) { m_inboxDir = dir; }

    // 发起单文件发送：对端地址 + 端口 + 文件名 + 本机昵称。返回任务 ID，0 表示连接未发起。
    quint64 sendFile(const QString &address, quint16 port, const QString &filePath,
                     const QString &peerName);

    QVector<domain::LanTransfer> tasks() const;
    void cancelAll();

signals:
    void transferChanged(const domain::LanTransfer &task);
    void fileReceived(const QString &path, const QString &peerName);
    void errorOccurred(const QString &error);

private slots:
    void onNewConnection();
    void onSessionProgress(quint64 taskId, qint64 done, qint64 total);
    void onSessionFinished(quint64 taskId, const QString &localPath, const QString &peerName);
    void onSessionFailed(quint64 taskId, const QString &error);
    void onSessionCancelled(quint64 taskId);

private:
    void track(LanTransferSession *session);
    domain::LanTransfer *findTask(quint64 taskId);

    QString m_deviceId;
    QString m_name;
    QString m_inboxDir;
    quint16 m_tcpPort = 0;
    bool m_running = false;
    QTcpServer *m_server = nullptr;
    QHash<quint64, LanTransferSession *> m_sessions;
    QHash<quint64, domain::LanTransfer> m_tasks;
};

} // namespace lan
} // namespace services
} // namespace miaolan
