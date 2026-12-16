#include "services/search/SearchService.h"

#include "infra/Runnable.h"
#include "platform/linux/InotifyTreeWatcher.h"
#include "services/search/IndexStore.h"
#include "services/search/LocalScanner.h"

#include <QElapsedTimer>
#include <QHash>
#include <QMetaObject>
#include <QThreadPool>

namespace miaolan {
namespace services {
namespace {

QStringList cleanRoots(const QStringList &roots)
{
    QStringList result;
    for (const QString &raw : roots) {
        const QString value = raw.trimmed();
        if (!value.isEmpty() && !result.contains(value)) {
            result.append(value);
        }
    }
    return result;
}

void postMain(QObject *context, const std::shared_ptr<std::atomic_bool> &alive,
              std::function<void()> fn)
{
    if (!alive || !alive->load()) {
        return;
    }
    QMetaObject::invokeMethod(
        context, [alive, fn]() { if (alive->load()) { fn(); } }, Qt::QueuedConnection);
}

} // namespace

SearchService::SearchService(const QString &dataDir, QObject *parent)
    : QObject(parent),
      m_dbPath(dataDir + QStringLiteral("/index.db")),
      m_engine(std::make_unique<SearchEngine>()),
      m_alive(std::make_shared<std::atomic_bool>(true)),
      m_scanCancel(std::make_shared<std::atomic_bool>(false)),
      m_scanning(std::make_shared<std::atomic_bool>(false)),
      m_ready(std::make_shared<std::atomic_bool>(false))
{
    qRegisterMetaType<domain::SearchResult>("miaolan::domain::SearchResult");
    qRegisterMetaType<QVector<domain::SearchResult>>("QVector<miaolan::domain::SearchResult>");

    m_writePool = new QThreadPool(this);
    m_writePool->setMaxThreadCount(1);
    m_queryPool = new QThreadPool(this);
    m_queryPool->setMaxThreadCount(2);
    m_remotePool = new QThreadPool(this);
    m_remotePool->setMaxThreadCount(2);

    m_watcher = new platform::InotifyTreeWatcher(this);
    connect(m_watcher, &platform::InotifyTreeWatcher::directoriesChanged, this,
            &SearchService::onDirectoriesChanged);
    connect(m_watcher, &platform::InotifyTreeWatcher::rescanRequired, this,
            &SearchService::onRescanRequired);
}

SearchService::~SearchService()
{
    m_alive->store(false);
    if (m_scanCancel) {
        m_scanCancel->store(true);
    }
    if (m_watcher) {
        m_watcher->stop();
    }
    for (const auto &cancel : m_remoteCancels) {
        if (cancel) {
            cancel->store(true);
        }
    }
    if (m_remotePool) {
        m_remotePool->clear();
        m_remotePool->waitForDone();
    }
    if (m_writePool) {
        m_writePool->clear();
        m_writePool->waitForDone();
    }
    if (m_queryPool) {
        m_queryPool->clear();
        m_queryPool->waitForDone();
    }
}

QStringList SearchService::defaultExcludes()
{
    return LocalScanner::defaultExcludes();
}

QString SearchService::dbPath() const
{
    return m_dbPath;
}

bool SearchService::open(QString *error)
{
    if (!m_store) {
        m_store = std::make_unique<IndexStore>(m_dbPath);
    }
    return m_store->open(error);
}

bool SearchService::start(const QStringList &roots, const QStringList &excludes)
{
    QString error;
    if (!open(&error)) {
        emit statusChanged(QStringLiteral("索引初始化失败：%1").arg(error));
        emit scanFinished(0, error, false);
        return false;
    }
    m_roots = cleanRoots(roots);
    m_excludes = excludes;
    m_watcher->setRoots(m_roots, m_excludes);
    enqueueScan(m_roots, m_excludes, true);
    return true;
}

void SearchService::setRoots(const QStringList &roots)
{
    configure(roots, m_excludes);
}

void SearchService::setExcludes(const QStringList &excludes)
{
    configure(m_roots, excludes);
}

void SearchService::configure(const QStringList &roots, const QStringList &excludes)
{
    m_roots = cleanRoots(roots);
    m_excludes = excludes;
    m_watcher->setRoots(m_roots, m_excludes);
    rescan();
}

void SearchService::rescan()
{
    if (!m_store) {
        return;
    }
    enqueueScan(m_roots, m_excludes, false);
}

void SearchService::rebuildIndex()
{
    if (!m_store) {
        return;
    }
    enqueueScan(m_roots, m_excludes, true);
}

void SearchService::cancelScan()
{
    m_scanCancel->store(true);
}

void SearchService::stop()
{
    m_watcher->stop();
    m_scanCancel->store(true);
}

bool SearchService::isReady() const
{
    return m_ready->load();
}

bool SearchService::isScanning() const
{
    return m_scanning->load();
}

int SearchService::indexedCount() const
{
    QMutexLocker locker(&m_engineMutex);
    return m_engine ? m_engine->indexedCount() : 0;
}

void SearchService::enqueueWrite(std::function<void()> task)
{
    m_writePool->start(new infra::FunctionRunnable(std::move(task)));
}

void SearchService::enqueueScan(const QStringList &roots, const QStringList &excludes,
                                bool reloadMemory)
{
    SearchService *self = this;
    const std::shared_ptr<std::atomic_bool> alive = m_alive;
    enqueueWrite([self, alive, roots, excludes, reloadMemory]() {
        if (alive->load()) {
            self->performScan(roots, excludes, reloadMemory);
        }
    });
}

void SearchService::performScan(const QStringList &roots, const QStringList &excludes,
                                bool reloadMemory)
{
    SearchService *self = this;
    const std::shared_ptr<std::atomic_bool> alive = m_alive;
    m_scanCancel->store(false);
    m_scanning->store(true);
    QString error;
    int indexed = 0;

    if (reloadMemory) {
        postMain(self, alive, [self]() {
            emit self->statusChanged(QStringLiteral("索引加载中…"));
        });
        {
            QMutexLocker locker(&m_engineMutex);
            m_engine->setStore(m_store.get());
            m_engine->rebuild(&error);
            indexed = m_engine->indexedCount();
        }
        if (!error.isEmpty()) {
            m_ready->store(false);
            m_scanning->store(false);
            postMain(self, alive, [self, error]() {
                emit self->statusChanged(QStringLiteral("索引载入失败：%1").arg(error));
                emit self->scanFinished(0, error, false);
            });
            return;
        }
        m_ready->store(true);
        postMain(self, alive, [self, indexed]() {
            emit self->indexReady(indexed);
            emit self->statusChanged(
                QStringLiteral("索引已载入（%1 项），正在扫描…").arg(indexed));
        });
    } else {
        postMain(self, alive, [self]() {
            emit self->statusChanged(QStringLiteral("正在扫描索引…"));
        });
    }

    LocalScanner scanner;
    const std::shared_ptr<std::atomic_bool> cancel = m_scanCancel;
    const ScanReport report = scanner.scan(
        m_store.get(), roots, excludes, cancel.get(),
        [self, alive](int scanned, const QString &dir) {
            postMain(self, alive, [self, scanned, dir]() {
                emit self->scanProgress(scanned, dir);
            });
        });

    QString scanError = report.error;
    {
        QMutexLocker locker(&m_engineMutex);
        QString syncError;
        if (!m_engine->syncChanges(&syncError) && scanError.isEmpty()) {
            scanError = syncError;
        }
        indexed = m_engine->indexedCount();
    }
    m_scanning->store(false);

    const bool cancelled = report.cancelled;
    postMain(self, alive, [self, report, scanError, indexed, cancelled]() {
        emit self->scanFinished(report.scanned, scanError, cancelled);
        emit self->indexChanged();
        if (cancelled) {
            emit self->statusChanged(QStringLiteral("扫描已取消"));
        } else if (scanError.isEmpty()) {
            emit self->statusChanged(QStringLiteral("索引就绪：%1 项").arg(indexed));
        } else {
            emit self->statusChanged(QStringLiteral("扫描完成但有问题：%1").arg(scanError));
        }
    });
}

void SearchService::onDirectoriesChanged(const QStringList &directories)
{
    if (!m_store || directories.isEmpty()) {
        return;
    }
    SearchService *self = this;
    const std::shared_ptr<std::atomic_bool> alive = m_alive;
    const std::shared_ptr<std::atomic_bool> cancel = m_scanCancel;
    const QStringList excludes = m_excludes;
    enqueueWrite([self, alive, cancel, directories, excludes]() {
        if (!alive->load()) {
            return;
        }
        cancel->store(false);
        QVector<domain::SourceRecord> sources;
        self->m_store->loadSources(&sources);
        QHash<QString, qint64> rootIds;
        for (const domain::SourceRecord &source : sources) {
            if (source.type == domain::SourceType::Local) {
                rootIds.insert(source.root, source.id);
            }
        }
        LocalScanner scanner;
        bool touched = false;
        for (const QString &dir : directories) {
            if (!alive->load()) {
                return;
            }
            QString bestRoot;
            qint64 bestId = 0;
            for (auto it = rootIds.constBegin(); it != rootIds.constEnd(); ++it) {
                const QString &root = it.key();
                if ((dir == root || dir.startsWith(root + QLatin1Char('/')))
                    && root.size() > bestRoot.size()) {
                    bestRoot = root;
                    bestId = it.value();
                }
            }
            if (bestId <= 0) {
                continue;
            }
            if (scanner.refreshDirectory(self->m_store.get(), bestId, bestRoot, dir, excludes,
                                         cancel.get())) {
                touched = true;
            }
        }
        if (!touched) {
            return;
        }
        {
            QMutexLocker locker(&self->m_engineMutex);
            self->m_engine->syncChanges(nullptr);
        }
        postMain(self, alive, [self]() { emit self->indexChanged(); });
    });
}

void SearchService::onRescanRequired()
{
    rescan();
}

quint64 SearchService::requestSearch(const QString &query, const domain::FilterSpec &filter,
                                     int limit)
{
    const quint64 requestId = ++m_nextSearchId;
    SearchService *self = this;
    const std::shared_ptr<std::atomic_bool> alive = m_alive;
    m_queryPool->start(new infra::FunctionRunnable([self, alive, requestId, query, filter,
                                                    limit]() {
        if (!alive->load()) {
            return;
        }
        QElapsedTimer timer;
        timer.start();
        QVector<domain::SearchResult> results;
        if (limit > 0) {
            QMutexLocker locker(&self->m_engineMutex);
            results = self->m_engine->search(query, filter, limit + 1);
        }
        bool truncated = false;
        if (limit > 0 && results.size() > limit) {
            results.resize(limit);
            truncated = true;
        }
        const qint64 elapsed = timer.elapsed();
        if (!alive->load()) {
            return;
        }
        QMetaObject::invokeMethod(
            self,
            [self, alive, requestId, results, truncated, elapsed]() {
                if (alive->load()) {
                    emit self->searchFinished(requestId, results, truncated, elapsed);
                }
            },
            Qt::QueuedConnection);
    }));
    return requestId;
}

QVector<domain::SearchResult> SearchService::searchSync(const QString &query,
                                                        const domain::FilterSpec &filter,
                                                        int limit)
{
    QMutexLocker locker(&m_engineMutex);
    return m_engine->search(query, filter, limit);
}

} // namespace services
} // namespace miaolan
