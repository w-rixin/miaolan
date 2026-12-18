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
// 发送端维护待发队列并限制同时进行的任务数（默认 2），避免占满局域网带宽。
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
    // 新建发送会话使用新名称（已在传输中的任务保持发起时的名称）。
    void setDisplayName(const QString &name) { m_name = name; }

    int maxConcurrent() const { return m_maxConcurrent; }
    void setMaxConcurrent(int value);

    // 发起发送：对端地址 + 端口 + 本机文件 + 接收端相对路径 + 对端昵称。
    // 任务入队，受并发限额调度；返回任务 ID，0 表示未入队。
    quint64 sendFile(const QString &address, quint16 port, const QString &filePath,
                     const QString &peerName, const QString &relPath = QString());

    QVector<domain::LanTransfer> tasks() const;
    void cancelAll();
    // 失败任务重试：用保留的连接参数重新入队（仅限发送失败的已结束任务）。
    bool retryTransfer(quint64 taskId);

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
    struct PendingSend {
        QString address;
        quint16 port = 0;
        QString filePath;
        QString relPath;
        QString peerName;
        quint64 taskId = 0;
        int retryCount = 0;
    };
    void track(LanTransferSession *session, const QString &peerName, const QString &relPath,
               const QString &filePath = QString());
    void pumpQueue();
    void releaseSlot(quint64 taskId);
    domain::LanTransfer *findTask(quint64 taskId);

    QString m_deviceId;
    QString m_name;
    QString m_inboxDir;
    quint16 m_tcpPort = 0;
    bool m_running = false;
    int m_generation = 0; // stop/cancelAll 后自增，使已排队的续传回调失效
    int m_maxConcurrent = 2;
    int m_activeOutgoing = 0;
    QTcpServer *m_server = nullptr;
    QHash<quint64, LanTransferSession *> m_sessions;
    QHash<quint64, domain::LanTransfer> m_tasks;
    QHash<quint64, PendingSend> m_pendingInfo; // 已入队任务的连接信息，供断线重连续传
    QHash<quint64, PendingSend> m_failedInfo;  // 最终失败任务的参数，供手动重试
    QVector<PendingSend> m_pending;
    struct SpeedSample {
        qint64 done = 0;
        qint64 msecs = 0;
    };
    QHash<quint64, SpeedSample> m_speedSamples; // 速度采样：上次进度字节与时间
};

} // namespace lan
} // namespace services
} // namespace miaolan
