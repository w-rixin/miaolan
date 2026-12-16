#pragma once

#include "domain/RemoteModels.h"

#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVector>

namespace miaolan {
namespace services {
class CredentialStore;
class SettingsStore;
}
namespace commands {

// 远程连接配置与操作控制器：连接配置存 settings 的 remote/connections，
// 密码经 CredentialStore 加密保存；列表/上传/下载在后台线程执行，结果以信号回到主线程。
class RemoteController : public QObject
{
    Q_OBJECT

public:
    explicit RemoteController(services::SettingsStore *settings, QObject *parent = nullptr);
    ~RemoteController() override;

    static constexpr int kMaxConnections = 50;

    // 未打开本地目录时的默认下载目录（用户主目录）。
    static QString defaultDownloadDir();

    void load();
    const QList<domain::RemoteConnection> &connections() const { return m_connections; }
    const domain::RemoteConnection *findConnection(const QString &id) const;

    bool addConnection(const domain::RemoteConnection &connection, const QString &password,
                       QString *error = nullptr);
    // rememberPassword 为 true 且 password 为空时保留原密码；为 false 时清除已保存密码。
    bool updateConnection(const domain::RemoteConnection &connection, const QString &password,
                          bool rememberPassword, QString *error = nullptr);
    bool removeConnection(const QString &id, QString *error = nullptr);
    bool clearPassword(const QString &id, QString *error = nullptr);
    QString passwordFor(const QString &id) const;

    quint64 listRemote(const QString &connectionId, const QString &remotePath);
    quint64 downloadRemote(const QString &connectionId, const QStringList &remotePaths,
                           const QString &localDir);
    quint64 uploadRemote(const QString &connectionId, const QStringList &localPaths,
                         const QString &remoteDir);
    // 远程↔远程复制：经本地临时目录中转（先下载后上传），支持目录与多选。
    quint64 copyRemoteEntries(const QString &sourceConnectionId, const QStringList &remotePaths,
                              const QString &destConnectionId, const QString &destDir);
    // 远程目录操作：在 parentDir 下新建文件夹、重命名单个项目、删除文件与（空）文件夹。
    quint64 makeRemoteDirectory(const QString &connectionId, const QString &parentDir,
                                const QString &name);
    quint64 renameRemoteEntry(const QString &connectionId, const QString &remotePath,
                              const QString &newName);
    quint64 deleteRemoteEntries(const QString &connectionId, const QStringList &filePaths,
                                const QStringList &dirPaths);
    bool isBusy() const { return m_pending > 0; }

signals:
    void connectionsChanged();
    void busyChanged(bool busy);
    void listFinished(quint64 requestId, const QString &connectionId, const QString &remotePath,
                      const QVector<miaolan::domain::RemoteEntry> &entries, bool ok,
                      const QString &error);
    void transferFinished(quint64 requestId, const QString &connectionId, const QString &message,
                          bool ok, const QString &error);
    // 传输/复制进度（已按 ~120ms 节流）：label 为当前项，total 为 0 表示大小未知。
    void transferProgress(quint64 requestId, const QString &connectionId, const QString &label,
                          qint64 done, qint64 total);

private:
    bool persist(const QList<domain::RemoteConnection> &next, QString *error);
    bool storePassword(const domain::RemoteConnection &connection, const QString &password,
                       QString *error);
    void beginRequest();
    void endRequest();
    quint64 rejectTransfer(const QString &connectionId, const QString &message);

    services::SettingsStore *m_settings = nullptr;
    services::CredentialStore *m_credentials = nullptr;
    QList<domain::RemoteConnection> m_connections;
    quint64 m_nextRequest = 0;
    int m_pending = 0;
};

} // namespace commands
} // namespace miaolan
