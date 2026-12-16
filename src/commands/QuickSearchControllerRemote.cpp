#include "commands/QuickSearchController.h"

#include "commands/RemoteController.h"
#include "domain/RemoteModels.h"
#include "services/search/RemoteIndexer.h"
#include "services/search/SearchService.h"
#include "services/settings/SettingsStore.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QJsonValue>

namespace miaolan {
namespace commands {
namespace {

const char *const kRemoteSourcesKey = "search/remoteSources";
const char *const kContentEnabledKey = "search/contentEnabled";
constexpr int kMaxRemoteSources = 50;

QString uriOf(const domain::RemoteIndexSource &source)
{
    return services::RemoteIndexer::sourceUri(source.connectionId, source.remotePath);
}

bool sameSource(const domain::RemoteIndexSource &a, const domain::RemoteIndexSource &b)
{
    return a.connectionId == b.connectionId && a.remotePath == b.remotePath;
}

bool nestedPath(const QString &a, const QString &b)
{
    return a == QStringLiteral("/") || b == QStringLiteral("/") || a == b
           || a.startsWith(b + QLatin1Char('/')) || b.startsWith(a + QLatin1Char('/'));
}

} // namespace

void QuickSearchController::readRemoteSources()
{
    m_remoteSources.clear();
    if (!m_settings) {
        return;
    }
    const QJsonValue value = m_settings->value(QString::fromLatin1(kRemoteSourcesKey));
    const QJsonArray array = value.toArray();
    for (const QJsonValue &item : array) {
        if (!item.isObject() || m_remoteSources.size() >= kMaxRemoteSources) {
            continue;
        }
        const QJsonObject object = item.toObject();
        domain::RemoteIndexSource source;
        source.connectionId = object.value(QStringLiteral("connectionId")).toString().trimmed();
        QString path;
        if (source.connectionId.isEmpty()
            || !domain::normalizeRemotePath(object.value(QStringLiteral("remotePath")).toString(),
                                            &path, nullptr)) {
            continue;
        }
        source.remotePath = path;
        if (m_remote && !m_remote->findConnection(source.connectionId)) {
            continue;
        }
        bool duplicate = false;
        for (const domain::RemoteIndexSource &existing : m_remoteSources) {
            if (sameSource(existing, source)) {
                duplicate = true;
                break;
            }
        }
        if (!duplicate) {
            m_remoteSources.append(source);
        }
    }
}

bool QuickSearchController::persistRemoteSources(QString *error)
{
    if (!m_settings) {
        return true;
    }
    QJsonArray array;
    for (const domain::RemoteIndexSource &source : m_remoteSources) {
        QJsonObject object;
        object.insert(QStringLiteral("connectionId"), source.connectionId);
        object.insert(QStringLiteral("remotePath"), source.remotePath);
        array.append(object);
    }
    m_settings->setValue(QString::fromLatin1(kRemoteSourcesKey), array);
    QString saveError;
    if (!m_settings->save(&saveError)) {
        if (error) {
            *error = saveError;
        }
        m_status = QStringLiteral("保存远程索引源失败：%1").arg(saveError);
        emit statusChanged(m_status);
        return false;
    }
    return true;
}

void QuickSearchController::onRemoteConnectionsChanged()
{
    if (!m_remote) {
        return;
    }
    QVector<domain::RemoteIndexSource> kept;
    for (const domain::RemoteIndexSource &source : m_remoteSources) {
        if (m_remote->findConnection(source.connectionId)) {
            kept.append(source);
            continue;
        }
        if (m_search) {
            m_search->removeRemoteSource(uriOf(source));
        }
    }
    if (kept.size() == m_remoteSources.size()) {
        return;
    }
    m_remoteSources = kept;
    QString error;
    persistRemoteSources(&error);
}

bool QuickSearchController::saveRemoteSources(const QVector<domain::RemoteIndexSource> &sources,
                                              QString *error)
{
    if (error) {
        error->clear();
    }
    const auto fail = [error](const QString &message) {
        if (error) {
            *error = message;
        }
        return false;
    };
    if (sources.size() > kMaxRemoteSources) {
        return fail(QStringLiteral("远程索引源最多 %1 个").arg(kMaxRemoteSources));
    }
    QVector<domain::RemoteIndexSource> normalized;
    for (const domain::RemoteIndexSource &raw : sources) {
        const QString connectionId = raw.connectionId.trimmed();
        if (connectionId.isEmpty()) {
            return fail(QStringLiteral("远程索引源缺少连接"));
        }
        if (m_remote && !m_remote->findConnection(connectionId)) {
            return fail(QStringLiteral("未找到远程连接：%1").arg(connectionId));
        }
        QString path;
        QString pathError;
        if (!domain::normalizeRemotePath(raw.remotePath, &path, &pathError)) {
            return fail(pathError.isEmpty() ? QStringLiteral("远程目录无效") : pathError);
        }
        domain::RemoteIndexSource source;
        source.connectionId = connectionId;
        source.remotePath = path;
        for (const domain::RemoteIndexSource &other : normalized) {
            if (other.connectionId != connectionId) {
                continue;
            }
            if (sameSource(other, source)) {
                return fail(QStringLiteral("远程索引源重复：%1").arg(path));
            }
            if (nestedPath(other.remotePath, path)) {
                return fail(QStringLiteral("远程索引目录不能相互包含：%1 与 %2")
                                .arg(other.remotePath, path));
            }
        }
        normalized.append(source);
    }

    const QVector<domain::RemoteIndexSource> previous = m_remoteSources;
    const QJsonValue previousValue =
        m_settings ? m_settings->value(QString::fromLatin1(kRemoteSourcesKey)) : QJsonValue();
    m_remoteSources = normalized;
    QString persistError;
    if (!persistRemoteSources(&persistError)) {
        m_remoteSources = previous;
        if (m_settings) {
            m_settings->setValue(QString::fromLatin1(kRemoteSourcesKey), previousValue);
        }
        return fail(persistError);
    }
    if (m_search) {
        for (const domain::RemoteIndexSource &old : previous) {
            bool stillConfigured = false;
            for (const domain::RemoteIndexSource &next : normalized) {
                if (sameSource(old, next)) {
                    stillConfigured = true;
                    break;
                }
            }
            if (!stillConfigured) {
                m_search->removeRemoteSource(uriOf(old));
            }
        }
        syncRemoteSources();
    }
    return true;
}

void QuickSearchController::syncRemoteSources()
{
    if (!m_search || !m_remote || m_remoteSources.isEmpty()) {
        return;
    }
    const QStringList excludes = m_search->excludes();
    for (const domain::RemoteIndexSource &source : m_remoteSources) {
        const domain::RemoteConnection *connection =
            m_remote->findConnection(source.connectionId);
        if (!connection) {
            continue;
        }
        m_search->syncRemoteSource(*connection, m_remote->passwordFor(connection->id),
                                   source.remotePath, excludes);
    }
}

bool QuickSearchController::syncRemoteSource(const QString &connectionId, const QString &remotePath,
                                             QString *error)
{
    const auto fail = [error](const QString &message) {
        if (error) {
            *error = message;
        }
        return false;
    };
    if (!m_search || !m_remote) {
        return fail(QStringLiteral("远程索引不可用"));
    }
    const domain::RemoteConnection *connection =
        m_remote->findConnection(connectionId.trimmed());
    if (!connection) {
        return fail(QStringLiteral("未找到远程连接：%1").arg(connectionId.trimmed()));
    }
    QString path;
    QString pathError;
    if (!domain::normalizeRemotePath(remotePath, &path, &pathError)) {
        return fail(pathError.isEmpty() ? QStringLiteral("远程目录无效") : pathError);
    }
    domain::RemoteIndexSource target;
    target.connectionId = connection->id;
    target.remotePath = path;
    bool configured = false;
    for (const domain::RemoteIndexSource &source : m_remoteSources) {
        if (sameSource(source, target)) {
            configured = true;
            break;
        }
    }
    if (!configured) {
        return fail(QStringLiteral("该远程目录未加入索引源：%1").arg(path));
    }
    m_search->syncRemoteSource(*connection, m_remote->passwordFor(connection->id), path,
                               m_search->excludes());
    if (error) {
        error->clear();
    }
    return true;
}

bool QuickSearchController::setContentSearchEnabled(bool enabled, QString *error)
{
    if (error) {
        error->clear();
    }
    const bool previous = m_contentSearchEnabled;
    m_contentSearchEnabled = enabled;
    if (m_settings) {
        m_settings->setValue(QString::fromLatin1(kContentEnabledKey), enabled);
        QString saveError;
        if (!m_settings->save(&saveError)) {
            m_contentSearchEnabled = previous;
            m_settings->setValue(QString::fromLatin1(kContentEnabledKey), previous);
            if (error) {
                *error = saveError;
            }
            return false;
        }
    }
    if (m_search) {
        m_search->setContentIndexing(enabled);
    }
    return true;
}

} // namespace commands
} // namespace miaolan
