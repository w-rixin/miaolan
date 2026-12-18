#pragma once

#include "domain/LanModels.h"

#include <QObject>
#include <QString>
#include <QStringList>
#include <QVector>
#include <QtGlobal>

namespace miaolan {
namespace services {
class SettingsStore;
namespace lan {
class LanDiscovery;
class LanTransferManager;
} // namespace lan
} // namespace services

namespace commands {

// 局域网快传命令层：组合发现与传输服务、持久化设置，是 UI 唯一入口。
// 局域网即信任边界：无 PIN、无配对、无信任审批。
class LanController : public QObject
{
    Q_OBJECT

public:
    explicit LanController(services::SettingsStore *settings, QObject *parent = nullptr);
    ~LanController() override;

    // 从设置载入并启动服务；返回是否成功。
    bool start(QString *error = nullptr);
    void stop();
    bool isRunning() const;

    // 设备昵称与自定义用户名（均可改，随心跳广播）。
    QString displayName() const { return m_displayName; }
    void setDisplayName(const QString &name);
    QString userName() const { return m_userName; }
    void setUserName(const QString &name);

    QVector<domain::LanPeer> peers() const;
    QVector<domain::LanTransfer> tasks() const;
    QString inboxDir() const;
    void setInboxDir(const QString &dir);
    bool autoAccept() const { return m_autoAccept; }
    void setAutoAccept(bool enabled);
    bool notify() const { return m_notify; }
    void setNotify(bool enabled);
    QString deviceId() const { return m_deviceId; }

    // 发送单文件到指定设备（在线设备）。返回任务 ID，0 表示未发起。
    quint64 sendFile(const QString &peerId, const QString &filePath, QString *error = nullptr);
    // 批量发送（拖放/右键「发送到」多选）：目录递归展开为文件清单并保留相对路径。
    // 返回发起的任务数。
    int sendFiles(const QString &peerId, const QStringList &filePaths, QString *error = nullptr);
    void cancelAll();
    // 失败任务重试：复用原任务参数重新入队；成功返回 true。
    bool retryTransfer(quint64 taskId, QString *error = nullptr);

    // 同时进行的发送任务数（1–8），持久化到设置。
    int maxConcurrent() const { return m_maxConcurrent; }
    void setMaxConcurrent(int value);

    // 供设置页读取/修改的端口（重启后生效）。
    quint16 udpPort() const { return m_udpPort; }
    quint16 tcpPort() const { return m_tcpPort; }
    void setPorts(quint16 udp, quint16 tcp);

signals:
    void peersChanged();
    void transferChanged(const domain::LanTransfer &task);
    void fileReceived(const QString &path, const QString &peerName);
    void errorOccurred(const QString &error);
    void displayNameChanged(const QString &name);

private:
    void loadSettings();
    void persist();
    QString defaultInboxDir() const;
    QString effectiveDisplayName() const;
    void applyIdentityToServices();

    services::SettingsStore *m_settings = nullptr;
    services::lan::LanDiscovery *m_discovery = nullptr;
    services::lan::LanTransferManager *m_transfer = nullptr;

    QString m_deviceId;
    QString m_displayName;
    QString m_userName;
    QString m_inboxDir;
    bool m_autoAccept = true;
    bool m_notify = true;
    int m_maxConcurrent = 2;
    quint16 m_udpPort = 28716;
    quint16 m_tcpPort = 28715;
};

} // namespace commands
} // namespace miaolan
