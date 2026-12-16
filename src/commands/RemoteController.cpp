#include "commands/RemoteController.h"

#include "services/remote/CredentialStore.h"
#include "services/settings/SettingsStore.h"

#include <QDir>
#include <QJsonArray>
#include <QJsonValue>
#include <QUuid>

namespace miaolan {
namespace commands {
namespace {

const char *const kConnectionsKey = "remote/connections";

bool fail(QString *error, const QString &message)
{
    if (error) {
        *error = message;
    }
    return false;
}

bool nameTaken(const QList<domain::RemoteConnection> &connections, const QString &name,
               const QString &exceptId)
{
    for (const domain::RemoteConnection &connection : connections) {
        if (connection.id != exceptId && connection.name == name) {
            return true;
        }
    }
    return false;
}

} // namespace

RemoteController::RemoteController(services::SettingsStore *settings, QObject *parent)
    : QObject(parent), m_settings(settings)
{
    qRegisterMetaType<QVector<domain::RemoteEntry>>("QVector<miaolan::domain::RemoteEntry>");
    if (m_settings) {
        m_credentials =
            new services::CredentialStore(m_settings->configDir() + QStringLiteral("/credentials"),
                                          this);
    }
}

RemoteController::~RemoteController() = default;

QString RemoteController::defaultDownloadDir()
{
    return QDir::homePath();
}

const domain::RemoteConnection *RemoteController::findConnection(const QString &id) const
{
    const QString key = id.trimmed();
    for (const domain::RemoteConnection &connection : m_connections) {
        if (connection.id == key) {
            return &connection;
        }
    }
    return nullptr;
}

void RemoteController::load()
{
    m_connections.clear();
    if (m_settings) {
        const QJsonValue value = m_settings->value(QString::fromLatin1(kConnectionsKey));
        if (value.isArray()) {
            const QJsonArray array = value.toArray();
            for (const QJsonValue &item : array) {
                if (m_connections.size() >= kMaxConnections) {
                    break;
                }
                if (!item.isObject()) {
                    continue;
                }
                domain::RemoteConnection connection;
                QString error;
                if (!domain::remoteConnectionFromJson(item.toObject(), &connection, &error)) {
                    continue;
                }
                if (connection.id.isEmpty() || findConnection(connection.id)
                    || nameTaken(m_connections, connection.name, QString())) {
                    connection.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
                    if (nameTaken(m_connections, connection.name, QString())) {
                        continue;
                    }
                }
                m_connections.append(connection);
            }
        }
    }
    emit connectionsChanged();
}

bool RemoteController::persist(const QList<domain::RemoteConnection> &next, QString *error)
{
    if (!m_settings) {
        return fail(error, QStringLiteral("配置不可用"));
    }
    const QJsonValue previousValue = m_settings->value(QString::fromLatin1(kConnectionsKey));
    const QList<domain::RemoteConnection> previous = m_connections;
    m_connections = next;
    QJsonArray array;
    for (const domain::RemoteConnection &connection : m_connections) {
        array.append(domain::remoteConnectionToJson(connection));
    }
    m_settings->setValue(QString::fromLatin1(kConnectionsKey), array);
    if (!m_settings->save(error)) {
        m_connections = previous;
        m_settings->setValue(QString::fromLatin1(kConnectionsKey), previousValue);
        return false;
    }
    emit connectionsChanged();
    return true;
}

bool RemoteController::storePassword(const domain::RemoteConnection &connection,
                                     const QString &password, QString *error)
{
    if (!m_credentials) {
        return fail(error, QStringLiteral("凭据存储不可用"));
    }
    return m_credentials->setPassword(connection.id, connection.username, password, error);
}

bool RemoteController::addConnection(const domain::RemoteConnection &connection,
                                     const QString &password, QString *error)
{
    if (error) {
        error->clear();
    }
    if (!m_settings) {
        return fail(error, QStringLiteral("配置不可用"));
    }
    domain::RemoteConnection normalized;
    if (!domain::normalizeRemoteConnection(connection, &normalized, error)) {
        return false;
    }
    if (nameTaken(m_connections, normalized.name, QString())) {
        return fail(error, tr("已存在同名连接：%1").arg(normalized.name));
    }
    if (m_connections.size() >= kMaxConnections) {
        return fail(error, tr("最多保存 %1 个远程连接").arg(kMaxConnections));
    }
    if (normalized.id.isEmpty() || findConnection(normalized.id)) {
        normalized.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    }
    const QList<domain::RemoteConnection> previous = m_connections;
    QList<domain::RemoteConnection> next = previous;
    next.append(normalized);
    if (!persist(next, error)) {
        return false;
    }
    if (!password.isEmpty()) {
        QString passwordError;
        if (!storePassword(normalized, password, &passwordError)) {
            QString ignored;
            persist(previous, &ignored);
            return fail(error, passwordError);
        }
    }
    return true;
}

bool RemoteController::updateConnection(const domain::RemoteConnection &connection,
                                        const QString &password, bool rememberPassword,
                                        QString *error)
{
    if (error) {
        error->clear();
    }
    if (!m_settings) {
        return fail(error, QStringLiteral("配置不可用"));
    }
    const QString id = connection.id.trimmed();
    int index = -1;
    for (int i = 0; i < m_connections.size(); ++i) {
        if (m_connections.at(i).id == id) {
            index = i;
            break;
        }
    }
    if (index < 0) {
        return fail(error, tr("未找到远程连接：%1").arg(id));
    }
    domain::RemoteConnection normalized;
    if (!domain::normalizeRemoteConnection(connection, &normalized, error)) {
        return false;
    }
    normalized.id = id;
    if (nameTaken(m_connections, normalized.name, id)) {
        return fail(error, tr("已存在同名连接：%1").arg(normalized.name));
    }

    const domain::RemoteConnection previousConnection = m_connections.at(index);
    const QList<domain::RemoteConnection> previousList = m_connections;
    const QString previousPassword = passwordFor(id);
    bool passwordTouched = false;
    if (m_credentials) {
        if (normalized.username != previousConnection.username) {
            m_credentials->removePassword(id, previousConnection.username);
            passwordTouched = true;
        }
        if (!rememberPassword) {
            if (!m_credentials->removePassword(id, normalized.username)) {
                return fail(error, tr("无法清除已保存的密码"));
            }
            passwordTouched = true;
        } else if (!password.isEmpty()) {
            QString passwordError;
            if (!storePassword(normalized, password, &passwordError)) {
                if (passwordTouched) {
                    if (!previousPassword.isEmpty()) {
                        m_credentials->setPassword(previousConnection.id,
                                                   previousConnection.username, previousPassword);
                    }
                }
                return fail(error, passwordError);
            }
            passwordTouched = true;
        }
    }

    QList<domain::RemoteConnection> next = previousList;
    next[index] = normalized;
    if (!persist(next, error)) {
        if (passwordTouched && m_credentials) {
            if (previousPassword.isEmpty()) {
                m_credentials->removePassword(previousConnection.id, previousConnection.username);
            } else {
                m_credentials->setPassword(previousConnection.id, previousConnection.username,
                                           previousPassword);
            }
        }
        return false;
    }
    return true;
}

bool RemoteController::removeConnection(const QString &id, QString *error)
{
    if (error) {
        error->clear();
    }
    const QString key = id.trimmed();
    int index = -1;
    for (int i = 0; i < m_connections.size(); ++i) {
        if (m_connections.at(i).id == key) {
            index = i;
            break;
        }
    }
    if (index < 0) {
        return fail(error, tr("未找到远程连接：%1").arg(key));
    }
    QList<domain::RemoteConnection> next = m_connections;
    const domain::RemoteConnection removed = next.takeAt(index);
    if (!persist(next, error)) {
        return false;
    }
    if (m_credentials) {
        m_credentials->removePassword(removed.id, removed.username);
    }
    return true;
}

bool RemoteController::clearPassword(const QString &id, QString *error)
{
    if (error) {
        error->clear();
    }
    const domain::RemoteConnection *connection = findConnection(id);
    if (!connection) {
        return fail(error, tr("未找到远程连接：%1").arg(id.trimmed()));
    }
    if (!m_credentials) {
        return fail(error, tr("凭据存储不可用"));
    }
    if (!m_credentials->removePassword(connection->id, connection->username)) {
        return fail(error, tr("清除已保存密码失败"));
    }
    return true;
}

QString RemoteController::passwordFor(const QString &id) const
{
    const domain::RemoteConnection *connection = findConnection(id);
    if (!connection || !m_credentials) {
        return QString();
    }
    return m_credentials->password(connection->id, connection->username);
}

} // namespace commands
} // namespace miaolan
