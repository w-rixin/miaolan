#include "services/search/SearchService.h"

#include "infra/Runnable.h"
#include "services/search/IndexStore.h"
#include "services/search/RemoteIndexer.h"

#include <QMetaObject>
#include <QThreadPool>

namespace miaolan {
namespace services {
namespace {

void postToMain(QObject *context, const std::shared_ptr<std::atomic_bool> &alive,
                std::function<void()> fn)
{
    if (!alive || !alive->load()) {
        return;
    }
    QMetaObject::invokeMethod(
        context, [alive, fn]() { if (alive->load()) { fn(); } }, Qt::QueuedConnection);
}

} // namespace

void SearchService::syncRemoteSource(const domain::RemoteConnection &connection,
                                     const QString &password, const QString &remoteRoot,
                                     const QStringList &excludes)
{
    if (!m_store) {
        return;
    }
    SearchService *self = this;
    const std::shared_ptr<std::atomic_bool> alive = m_alive;
    QString root;
    QString error;
    if (!domain::normalizeRemotePath(remoteRoot, &root, &error)) {
        const QString uri = RemoteIndexer::sourceUri(connection.id, remoteRoot);
        const QString message =
            error.isEmpty() ? QStringLiteral("远程路径无效") : error;
        postToMain(self, alive, [self, uri, message]() {
            emit self->remoteSyncFinished(uri, false, 0, message);
            emit self->statusChanged(QStringLiteral("远程索引同步失败：%1").arg(message));
        });
        return;
    }
    const QString uri = RemoteIndexer::sourceUri(connection.id, root);
    if (uri.isEmpty()) {
        postToMain(self, alive, [self, uri]() {
            const QString message = QStringLiteral("远程连接标识无效");
            emit self->remoteSyncFinished(uri, false, 0, message);
            emit self->statusChanged(QStringLiteral("远程索引同步失败：%1").arg(message));
        });
        return;
    }
    if (const auto previous = m_remoteCancels.value(uri)) {
        previous->store(true);
    }
    const auto cancel = std::make_shared<std::atomic_bool>(false);
    m_remoteCancels.insert(uri, cancel);

    const domain::RemoteConnection conn = connection;
    const QString passwordCopy = password;
    const QStringList excludesCopy = excludes;
    const QString rootCopy = root;
    const QString connectionName = connection.name;
    postToMain(self, alive, [self, connectionName, rootCopy]() {
        emit self->statusChanged(
            QStringLiteral("正在同步远程索引：%1 %2").arg(connectionName, rootCopy));
    });
    m_remotePool->start(new infra::FunctionRunnable(
        [self, alive, cancel, conn, passwordCopy, rootCopy, excludesCopy, uri]() {
            if (!alive->load() || cancel->load()) {
                return;
            }
            const RemoteScanReport report = RemoteIndexer::scan(
                conn, passwordCopy, rootCopy, excludesCopy, cancel.get(), RemoteListFn(),
                [self, alive](int scanned, const QString &dir) {
                    postToMain(self, alive, [self, scanned, dir]() {
                        emit self->scanProgress(scanned, dir);
                    });
                });
            if (!alive->load()) {
                return;
            }
            if (cancel->load() || report.cancelled) {
                postToMain(self, alive, [self, uri, cancel]() {
                    if (self->m_remoteCancels.value(uri) == cancel) {
                        self->m_remoteCancels.remove(uri);
                    }
                    emit self->remoteSyncFinished(uri, false, 0, QStringLiteral("已取消"));
                });
                return;
            }
            self->enqueueWrite([self, alive, cancel, conn, rootCopy, uri, report]() {
                if (!alive->load() || cancel->load()) {
                    return;
                }
                if (!report.error.isEmpty()) {
                    const QString message = report.error;
                    postToMain(self, alive, [self, uri, cancel, message]() {
                        if (self->m_remoteCancels.value(uri) == cancel) {
                            self->m_remoteCancels.remove(uri);
                        }
                        emit self->remoteSyncFinished(uri, false, 0, message);
                        emit self->statusChanged(
                            QStringLiteral("远程索引同步失败：%1").arg(message));
                    });
                    return;
                }
                int changed = 0;
                QString applyError;
                const bool ok = RemoteIndexer::apply(self->m_store.get(), conn, rootCopy, report,
                                                     &changed, &applyError);
                if (ok) {
                    QMutexLocker locker(&self->m_engineMutex);
                    self->m_engine->syncChanges(nullptr);
                }
                const int indexed = report.entries.size();
                postToMain(self, alive, [self, uri, cancel, ok, indexed, applyError]() {
                    if (self->m_remoteCancels.value(uri) == cancel) {
                        self->m_remoteCancels.remove(uri);
                    }
                    emit self->indexChanged();
                    if (ok) {
                        emit self->remoteSyncFinished(uri, true, indexed, QString());
                        emit self->statusChanged(
                            QStringLiteral("远程索引已同步：%1 项").arg(indexed));
                    } else {
                        emit self->remoteSyncFinished(uri, false, 0, applyError);
                        emit self->statusChanged(
                            QStringLiteral("远程索引同步失败：%1").arg(applyError));
                    }
                });
            });
        }));
}

void SearchService::removeRemoteSource(const QString &uri)
{
    if (!m_store || uri.isEmpty()) {
        return;
    }
    if (const auto previous = m_remoteCancels.take(uri)) {
        previous->store(true);
    }
    SearchService *self = this;
    const std::shared_ptr<std::atomic_bool> alive = m_alive;
    enqueueWrite([self, alive, uri]() {
        if (!alive->load()) {
            return;
        }
        QVector<domain::SourceRecord> sources;
        self->m_store->loadSources(&sources);
        bool removed = false;
        for (const domain::SourceRecord &source : sources) {
            if (source.type == domain::SourceType::Ftp && source.uri == uri) {
                removed = self->m_store->deleteSource(source.id) || removed;
            }
        }
        if (!removed) {
            return;
        }
        {
            QMutexLocker locker(&self->m_engineMutex);
            self->m_engine->syncChanges(nullptr);
        }
        postToMain(self, alive, [self]() { emit self->indexChanged(); });
    });
}

} // namespace services
} // namespace miaolan
