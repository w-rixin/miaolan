#pragma once

#include <QByteArray>
#include <QMutex>
#include <QObject>
#include <QString>

class QJsonObject;

namespace miaolan {
namespace services {

// 远程密码保险箱：dataDir 下 32 字节随机密钥（.key）+ AES-256-CBC 加密的 credentials.dat，
// 文件权限 0600，配置与日志中不出现明文密码。
class CredentialStore : public QObject
{
    Q_OBJECT

public:
    explicit CredentialStore(const QString &dataDir, QObject *parent = nullptr);
    ~CredentialStore() override;

    bool isAvailable() const;

    bool setPassword(const QString &host, const QString &username, const QString &password,
                     QString *error = nullptr);
    QString password(const QString &host, const QString &username) const;
    bool removePassword(const QString &host, const QString &username);

private:
    bool loadKey();
    QJsonObject readMap() const;
    bool writeMap(const QJsonObject &map) const;
    QByteArray encrypt(const QByteArray &plain) const;
    QByteArray decrypt(const QByteArray &cipher) const;

    QString m_dataDir;
    QByteArray m_key;
    mutable QMutex m_mutex { QMutex::Recursive };
};

} // namespace services
} // namespace miaolan
