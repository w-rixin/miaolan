#pragma once

#include "domain/RemoteModels.h"
#include "domain/SearchModels.h"
#include "services/search/SearchEngine.h"

#include <QHash>
#include <QMutex>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVector>

#include <atomic>
#include <functional>
#include <memory>

class QThreadPool;
class QTimer;

namespace miaolan {
namespace platform {
class InotifyTreeWatcher;
}
namespace services {

class IndexStore;

// 快速检索服务（M4 移植秒搜索引链路）：
// IndexStore（SQLite）+ MemoryIndex + LocalScanner（后台首扫/重扫）+ inotify 递归增量。
// 写索引任务在单线程写池串行执行；查询在查询池执行并回主线程发 searchFinished。
class SearchService : public QObject
{
    Q_OBJECT

public:
    explicit SearchService(const QString &dataDir, QObject *parent = nullptr);
    ~SearchService() override;

    static QStringList defaultExcludes();

    QString dbPath() const;
    bool open(QString *error = nullptr);

    // 打开索引库、开始监听根目录，并在后台载入内存索引后执行扫描。
    bool start(const QStringList &roots, const QStringList &excludes = defaultExcludes());
    void setRoots(const QStringList &roots);
    void setExcludes(const QStringList &excludes);
    // 同时更新根目录与排除规则，只触发一次重扫。
    void configure(const QStringList &roots, const QStringList &excludes);
    void rescan();
    void rebuildIndex();
    void cancelScan();
    void stop();

    // 文本内容索引开关：开启后扫描结束时补齐本地文本文件内容索引，
    // 文件变更经防抖后增量补齐；关闭不影响已建立的内容索引。
    void setContentIndexing(bool enabled);
    bool isContentIndexing() const;

    // 远程索引源（FTP/FTPS/SFTP）：后台递归列目录后增量写入索引；同 uri 重复调用会取消上一次。
    // uri 为 remote://<连接 ID><远程路径>（与 RemoteIndexer::sourceUri 一致）。
    void syncRemoteSource(const domain::RemoteConnection &connection, const QString &password,
                          const QString &remoteRoot, const QStringList &excludes);
    // 移除远程索引源并清理其条目；在途同步会被取消。
    void removeRemoteSource(const QString &uri);

    bool isReady() const;
    bool isScanning() const;
    int indexedCount() const;
    QStringList roots() const { return m_roots; }
    QStringList excludes() const { return m_excludes; }

    // 后台查询：返回请求号，结果经 searchFinished 回到主线程。
    quint64 requestSearch(const QString &query, const domain::FilterSpec &filter,
                          int limit = 5000);
    // 同步查询（测试/诊断）。
    QVector<domain::SearchResult> searchSync(const QString &query,
                                             const domain::FilterSpec &filter,
                                             int limit = 5000);

signals:
    void statusChanged(const QString &status);
    void indexReady(int indexed);
    void scanProgress(int scanned, const QString &currentDir);
    void scanFinished(int scanned, const QString &error, bool cancelled);
    void indexChanged();
    void searchFinished(quint64 requestId,
                        const QVector<miaolan::domain::SearchResult> &results, bool truncated,
                        qint64 elapsedMs);
    // 一次远程索引源同步结束（成功/失败/取消/根目录不可读）；indexed 为本次收录条目数。
    void remoteSyncFinished(const QString &uri, bool ok, int indexed, const QString &error);

private slots:
    void onDirectoriesChanged(const QStringList &directories);
    void onRescanRequired();

private:
    void initContentTimer();
    void enqueueWrite(std::function<void()> task);
    void enqueueScan(const QStringList &roots, const QStringList &excludes, bool reloadMemory);
    void performScan(const QStringList &roots, const QStringList &excludes, bool reloadMemory);

    QString m_dbPath;
    std::unique_ptr<IndexStore> m_store;
    std::unique_ptr<SearchEngine> m_engine;
    platform::InotifyTreeWatcher *m_watcher = nullptr;
    QThreadPool *m_writePool = nullptr;
    QThreadPool *m_queryPool = nullptr;
    QThreadPool *m_remotePool = nullptr;
    QTimer *m_contentTimer = nullptr;
    QHash<QString, std::shared_ptr<std::atomic_bool>> m_remoteCancels;
    std::shared_ptr<std::atomic_bool> m_alive;
    std::shared_ptr<std::atomic_bool> m_scanCancel;
    std::shared_ptr<std::atomic_bool> m_scanning;
    std::shared_ptr<std::atomic_bool> m_ready;
    std::shared_ptr<std::atomic_bool> m_contentEnabled;
    QStringList m_roots;
    QStringList m_excludes;
    mutable QMutex m_engineMutex;
    quint64 m_nextSearchId = 0;
};

} // namespace services
} // namespace miaolan
