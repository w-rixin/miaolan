#include "commands/QuickSearchController.h"
#include "commands/RemoteController.h"
#include "domain/RemoteModels.h"
#include "domain/SearchModels.h"
#include "services/search/IndexStore.h"
#include "services/search/LocalScanner.h"
#include "services/search/RemoteIndexer.h"
#include "services/search/SearchEngine.h"
#include "services/settings/SettingsStore.h"

#include <QHash>
#include <QJsonArray>
#include <QJsonValue>
#include <QStringList>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QtTest>

#include <atomic>

using namespace miaolan;
using namespace miaolan::commands;
using namespace miaolan::domain;
using namespace miaolan::services;

namespace {

RemoteConnection makeConnection()
{
    RemoteConnection connection;
    connection.id = QStringLiteral("conn-1");
    connection.name = QStringLiteral("测试 FTP");
    connection.protocol = RemoteProtocol::Ftp;
    connection.host = QStringLiteral("ftp.example.com");
    connection.username = QStringLiteral("user");
    connection.remotePath = QStringLiteral("/");
    return connection;
}

RemoteEntry makeEntry(const QString &name, bool isDir, qint64 size = 0)
{
    RemoteEntry entry;
    entry.name = name;
    entry.isDir = isDir;
    entry.size = size;
    entry.mtime = 1700000000;
    return entry;
}

struct FakeServer {
    QHash<QString, QVector<RemoteEntry>> tree;
    QStringList requested;
    QString failPath;

    RemoteListFn lister()
    {
        return [this](const RemoteConnection &, const QString &path, const QString &,
                      QVector<RemoteEntry> *out, QString *error) {
            requested.append(path);
            if (!failPath.isEmpty() && path == failPath) {
                if (error) {
                    *error = QStringLiteral("550 目录不可读");
                }
                return false;
            }
            const auto it = tree.constFind(path);
            if (it == tree.constEnd()) {
                if (error) {
                    *error = QStringLiteral("550 目录不存在：%1").arg(path);
                }
                return false;
            }
            if (out) {
                *out = it.value();
            }
            return true;
        };
    }
};

FakeServer fullServer()
{
    FakeServer server;
    server.tree.insert(QStringLiteral("/"),
                       {makeEntry(QStringLiteral("docs"), true),
                        makeEntry(QStringLiteral("node_modules"), true),
                        makeEntry(QStringLiteral(".hidden"), true),
                        makeEntry(QStringLiteral("readme.txt"), false, 120),
                        makeEntry(QStringLiteral("empty"), true)});
    server.tree.insert(QStringLiteral("/docs"),
                       {makeEntry(QStringLiteral("a.txt"), false, 10),
                        makeEntry(QStringLiteral("sub"), true)});
    server.tree.insert(QStringLiteral("/docs/sub"),
                       {makeEntry(QStringLiteral("b.pdf"), false, 20)});
    server.tree.insert(QStringLiteral("/node_modules"),
                       {makeEntry(QStringLiteral("pkg.js"), false, 5)});
    server.tree.insert(QStringLiteral("/empty"), {});
    return server;
}

QStringList entryNames(const QVector<EntryRecord> &entries)
{
    QStringList names;
    for (const EntryRecord &entry : entries) {
        names.append(entry.name);
    }
    names.sort();
    return names;
}

bool hasResultNamed(const QVector<SearchResult> &results, const QString &name,
                    const QString &absPath = QString())
{
    for (const SearchResult &result : results) {
        if (result.name == name && (absPath.isEmpty() || result.absPath == absPath)) {
            return true;
        }
    }
    return false;
}

} // namespace

class TestRemoteIndex : public QObject
{
    Q_OBJECT

private slots:
    void scanBuildsRemoteEntries();
    void scanSubdirectoryRoot();
    void scanReportsFailuresAndCancel();
    void applyIndexesAndSearchesRemoteEntries();
    void applyRejectsFatalReport();
    void controllerValidatesRemoteSources();
};

void TestRemoteIndex::scanBuildsRemoteEntries()
{
    FakeServer server = fullServer();
    const RemoteConnection connection = makeConnection();
    std::atomic_bool cancel{false};
    const RemoteScanReport report = RemoteIndexer::scan(
        connection, QString(), QStringLiteral("/"), LocalScanner::defaultExcludes(), &cancel,
        server.lister());
    QVERIFY2(report.error.isEmpty(), qPrintable(report.error));
    QVERIFY(!report.cancelled);
    QCOMPARE(report.failedDirs, 0);
    QCOMPARE(report.scanned, 6);
    QCOMPARE(entryNames(report.entries),
             QStringList({QStringLiteral("a.txt"), QStringLiteral("b.pdf"), QStringLiteral("docs"),
                          QStringLiteral("empty"), QStringLiteral("readme.txt"),
                          QStringLiteral("sub")}));
    QVERIFY(!server.requested.contains(QStringLiteral("/node_modules")));
    QVERIFY(!server.requested.contains(QStringLiteral("/.hidden")));
    QVERIFY(server.requested.contains(QStringLiteral("/docs/sub")));

    QString aPath;
    QString aRel;
    for (const EntryRecord &entry : report.entries) {
        QCOMPARE(static_cast<int>(entry.sourceType), static_cast<int>(SourceType::Ftp));
        if (entry.name == QStringLiteral("a.txt")) {
            aPath = entry.absPath;
            aRel = entry.relPath;
            QCOMPARE(entry.size, qint64(10));
            QCOMPARE(entry.mtime, qint64(1700000000));
            QVERIFY(!entry.isDir);
        }
        if (entry.name == QStringLiteral("docs")) {
            QVERIFY(entry.isDir);
            QCOMPARE(entry.size, qint64(0));
        }
    }
    QCOMPARE(aPath, QStringLiteral("remote://conn-1/docs/a.txt"));
    QCOMPARE(aRel, QStringLiteral("docs/a.txt"));
}

void TestRemoteIndex::scanSubdirectoryRoot()
{
    FakeServer server = fullServer();
    const RemoteConnection connection = makeConnection();
    std::atomic_bool cancel{false};
    const RemoteScanReport report = RemoteIndexer::scan(
        connection, QString(), QStringLiteral("/docs"), QStringList(), &cancel, server.lister());
    QVERIFY2(report.error.isEmpty(), qPrintable(report.error));
    QCOMPARE(entryNames(report.entries),
             QStringList({QStringLiteral("a.txt"), QStringLiteral("b.pdf"),
                          QStringLiteral("sub")}));
    for (const EntryRecord &entry : report.entries) {
        if (entry.name == QStringLiteral("b.pdf")) {
            QCOMPARE(entry.absPath, QStringLiteral("remote://conn-1/docs/sub/b.pdf"));
            QCOMPARE(entry.relPath, QStringLiteral("sub/b.pdf"));
        }
        if (entry.name == QStringLiteral("a.txt")) {
            QCOMPARE(entry.relPath, QStringLiteral("a.txt"));
        }
    }
    QVERIFY(!server.requested.contains(QStringLiteral("/")));
}

void TestRemoteIndex::scanReportsFailuresAndCancel()
{
    const RemoteConnection connection = makeConnection();
    std::atomic_bool cancel{false};

    // 根目录不可读：致命错误，不返回任何条目。
    FakeServer missing = fullServer();
    missing.failPath = QStringLiteral("/nope");
    const RemoteScanReport rootFailed = RemoteIndexer::scan(
        connection, QString(), QStringLiteral("/nope"), QStringList(), &cancel, missing.lister());
    QVERIFY(!rootFailed.error.isEmpty());
    QVERIFY(rootFailed.entries.isEmpty());

    // 子目录不可读：继续扫描其余目录，记录失败计数。
    FakeServer partial = fullServer();
    partial.failPath = QStringLiteral("/docs");
    const RemoteScanReport report = RemoteIndexer::scan(
        connection, QString(), QStringLiteral("/"), LocalScanner::defaultExcludes(), &cancel,
        partial.lister());
    QVERIFY(report.error.isEmpty());
    QCOMPARE(report.failedDirs, 1);
    QCOMPARE(entryNames(report.entries),
             QStringList({QStringLiteral("docs"), QStringLiteral("empty"),
                          QStringLiteral("readme.txt")}));

    // 取消：不再列出任何目录。
    std::atomic_bool preCancelled{true};
    FakeServer cancelledServer = fullServer();
    const RemoteScanReport cancelled = RemoteIndexer::scan(
        connection, QString(), QStringLiteral("/"), QStringList(), &preCancelled,
        cancelledServer.lister());
    QVERIFY(cancelled.cancelled);
    QVERIFY(cancelled.entries.isEmpty());
    QVERIFY(cancelledServer.requested.isEmpty());

    // 非法根路径/无效连接直接报错。
    const RemoteScanReport badPath = RemoteIndexer::scan(
        connection, QString(), QStringLiteral("/a/../b"), QStringList(), &cancel,
        fullServer().lister());
    QVERIFY(!badPath.error.isEmpty());
    RemoteConnection invalid = connection;
    invalid.host.clear();
    const RemoteScanReport badConnection =
        RemoteIndexer::scan(invalid, QString(), QStringLiteral("/"), QStringList(), &cancel,
                            fullServer().lister());
    QVERIFY(!badConnection.error.isEmpty());
}

void TestRemoteIndex::applyIndexesAndSearchesRemoteEntries()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    IndexStore store(temp.path() + QStringLiteral("/index.db"));
    QString error;
    QVERIFY2(store.open(&error), qPrintable(error));

    FakeServer server = fullServer();
    const RemoteConnection connection = makeConnection();
    std::atomic_bool cancel{false};
    const RemoteScanReport report = RemoteIndexer::scan(
        connection, QString(), QStringLiteral("/"), LocalScanner::defaultExcludes(), &cancel,
        server.lister());
    QVERIFY(report.error.isEmpty());
    int changed = 0;
    QVERIFY2(RemoteIndexer::apply(&store, connection, QStringLiteral("/"), report, &changed,
                                  &error),
             qPrintable(error));
    QCOMPARE(changed, 6);

    QVector<SourceRecord> sources;
    QVERIFY(store.loadSources(&sources));
    QCOMPARE(sources.size(), 1);
    QCOMPARE(static_cast<int>(sources.at(0).type), static_cast<int>(SourceType::Ftp));
    QCOMPARE(sources.at(0).uri, QStringLiteral("remote://conn-1/"));
    QVERIFY(sources.at(0).lastSync > 0);
    QVERIFY(sources.at(0).status.contains(QStringLiteral("已同步")));

    SearchEngine engine(&store);
    QVERIFY2(engine.rebuild(&error), qPrintable(error));
    QCOMPARE(engine.indexedCount(), 6);

    FilterSpec all;
    const QVector<SearchResult> hits = engine.search(QStringLiteral("a.txt"), all, 100);
    QVERIFY(hasResultNamed(hits, QStringLiteral("a.txt"),
                           QStringLiteral("remote://conn-1/docs/a.txt")));
    bool sawRemote = false;
    for (const SearchResult &hit : hits) {
        if (hit.name == QStringLiteral("a.txt")) {
            QCOMPARE(static_cast<int>(hit.sourceType), static_cast<int>(SourceType::Ftp));
            sawRemote = true;
        }
    }
    QVERIFY(sawRemote);

    // 位置筛选：仅远程能命中，仅本地过滤掉远程条目。
    FilterSpec remoteOnly;
    remoteOnly.filterSourceType = true;
    remoteOnly.sourceType = SourceType::Ftp;
    const QVector<SearchResult> remoteHits =
        engine.search(QStringLiteral("a.txt"), remoteOnly, 100);
    QVERIFY(hasResultNamed(remoteHits, QStringLiteral("a.txt")));
    for (const SearchResult &hit : remoteHits) {
        QCOMPARE(static_cast<int>(hit.sourceType), static_cast<int>(SourceType::Ftp));
    }
    FilterSpec localOnly;
    localOnly.filterSourceType = true;
    localOnly.sourceType = SourceType::Local;
    QVERIFY(engine.search(QStringLiteral("a.txt"), localOnly, 100).isEmpty());

    // 远程侧删除 readme.txt 与 docs/sub 后重新同步：过期条目移除，未变条目不计变更。
    FakeServer next = fullServer();
    next.tree[QStringLiteral("/")] = {makeEntry(QStringLiteral("docs"), true),
                                      makeEntry(QStringLiteral("empty"), true)};
    next.tree[QStringLiteral("/docs")] = {makeEntry(QStringLiteral("a.txt"), false, 10)};
    const RemoteScanReport nextReport = RemoteIndexer::scan(
        connection, QString(), QStringLiteral("/"), LocalScanner::defaultExcludes(), &cancel,
        next.lister());
    QVERIFY(nextReport.error.isEmpty());
    int nextChanged = -1;
    QVERIFY2(RemoteIndexer::apply(&store, connection, QStringLiteral("/"), nextReport,
                                  &nextChanged, &error),
             qPrintable(error));
    QCOMPARE(nextChanged, 0);
    QVERIFY2(engine.syncChanges(&error), qPrintable(error));
    QCOMPARE(engine.indexedCount(), 3);
    QVERIFY(engine.search(QStringLiteral("readme"), all, 100).isEmpty());
    QVERIFY(engine.search(QStringLiteral("b.pdf"), all, 100).isEmpty());
    QVERIFY(hasResultNamed(engine.search(QStringLiteral("a.txt"), all, 100),
                           QStringLiteral("a.txt")));
    EntryRecord gone;
    QVERIFY(!store.loadEntryByPath(QStringLiteral("remote://conn-1/readme.txt"), &gone));

    // 修改文件大小会触发一次更新。
    FakeServer resized = next;
    resized.tree[QStringLiteral("/docs")] = {makeEntry(QStringLiteral("a.txt"), false, 99)};
    const RemoteScanReport resizedReport = RemoteIndexer::scan(
        connection, QString(), QStringLiteral("/"), LocalScanner::defaultExcludes(), &cancel,
        resized.lister());
    int resizedChanged = 0;
    QVERIFY(RemoteIndexer::apply(&store, connection, QStringLiteral("/"), resizedReport,
                                 &resizedChanged, &error));
    QCOMPARE(resizedChanged, 1);
    EntryRecord updated;
    QVERIFY(store.loadEntryByPath(QStringLiteral("remote://conn-1/docs/a.txt"), &updated));
    QCOMPARE(updated.size, qint64(99));
}

void TestRemoteIndex::applyRejectsFatalReport()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    IndexStore store(temp.path() + QStringLiteral("/index.db"));
    QString error;
    QVERIFY2(store.open(&error), qPrintable(error));
    RemoteScanReport report;
    report.error = QStringLiteral("550 登录失败");
    QVERIFY(!RemoteIndexer::apply(&store, makeConnection(), QStringLiteral("/"), report, nullptr,
                                  &error));
    QCOMPARE(error, QStringLiteral("550 登录失败"));
    QVector<SourceRecord> sources;
    QVERIFY(store.loadSources(&sources));
    QVERIFY(sources.isEmpty());
}

void TestRemoteIndex::controllerValidatesRemoteSources()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    SettingsStore settings(temp.path());
    QString error;
    QVERIFY2(settings.open(&error), qPrintable(error));

    RemoteConnection connection = makeConnection();
    connection.id.clear();
    connection.remotePath = QStringLiteral("/pub");
    RemoteController remote(&settings);
    remote.load();
    QVERIFY2(remote.addConnection(connection, QString(), &error), qPrintable(error));
    const QList<RemoteConnection> stored = remote.connections();
    QCOMPARE(stored.size(), 1);
    const QString connId = stored.at(0).id;
    QVERIFY(!connId.isEmpty());

    // 不接 SearchService，仅验证配置校验与持久化路径。
    QuickSearchController controller(nullptr, nullptr, &settings, &remote);

    QVector<RemoteIndexSource> sources;
    RemoteIndexSource source;
    source.connectionId = QStringLiteral("missing");
    source.remotePath = QStringLiteral("/");
    sources.append(source);
    QVERIFY(!controller.saveRemoteSources(sources, &error));
    QVERIFY(!error.isEmpty());

    source.connectionId = connId;
    source.remotePath = QStringLiteral("/a/../b");
    sources.clear();
    sources.append(source);
    QVERIFY(!controller.saveRemoteSources(sources, &error));

    RemoteIndexSource first;
    first.connectionId = connId;
    first.remotePath = QStringLiteral("/pub");
    RemoteIndexSource nested;
    nested.connectionId = connId;
    nested.remotePath = QStringLiteral("/pub/docs");
    QVector<RemoteIndexSource> pair;
    pair.append(first);
    pair.append(nested);
    QVERIFY(!controller.saveRemoteSources(pair, &error));
    QVERIFY(error.contains(QStringLiteral("包含")));
    RemoteIndexSource root;
    root.connectionId = connId;
    root.remotePath = QStringLiteral("/");
    pair.clear();
    pair.append(root);
    pair.append(first);
    QVERIFY(!controller.saveRemoteSources(pair, &error));
    pair.clear();
    pair.append(first);
    pair.append(first);
    QVERIFY(!controller.saveRemoteSources(pair, &error));

    RemoteIndexSource second;
    second.connectionId = connId;
    second.remotePath = QStringLiteral("/pub2/");
    pair.clear();
    pair.append(first);
    pair.append(second);
    QVERIFY2(controller.saveRemoteSources(pair, &error), qPrintable(error));
    QCOMPARE(controller.remoteSources().size(), 2);
    QCOMPARE(controller.remoteSources().at(1).remotePath, QStringLiteral("/pub2"));
    const QJsonValue saved = settings.value(QStringLiteral("search/remoteSources"));
    QVERIFY(saved.isArray());
    QCOMPARE(saved.toArray().size(), 2);
    QCOMPARE(saved.toArray().at(0).toObject().value(QStringLiteral("connectionId")).toString(),
             connId);
    QCOMPARE(saved.toArray().at(0).toObject().value(QStringLiteral("remotePath")).toString(),
             QStringLiteral("/pub"));

    // 删除远程连接后对应索引源自动清理并落盘。
    QVERIFY2(remote.removeConnection(connId, &error), qPrintable(error));
    QVERIFY(controller.remoteSources().isEmpty());
    QCOMPARE(settings.value(QStringLiteral("search/remoteSources")).toArray().size(), 0);

    // 自动刷新间隔：范围校验、持久化与定时器启停。
    QVERIFY(!controller.setRemoteAutoRefreshMinutes(-1, &error));
    QVERIFY(!error.isEmpty());
    QVERIFY(!controller.setRemoteAutoRefreshMinutes(1441, &error));
    QVERIFY2(controller.setRemoteAutoRefreshMinutes(15, &error), qPrintable(error));
    QCOMPARE(controller.remoteAutoRefreshMinutes(), 15);
    QVERIFY(controller.isRemoteAutoRefreshActive());
    QCOMPARE(settings.value(QStringLiteral("search/remoteAutoRefreshMinutes")).toInt(), 15);
    QVERIFY2(controller.setRemoteAutoRefreshMinutes(0, &error), qPrintable(error));
    QVERIFY(!controller.isRemoteAutoRefreshActive());
    QCOMPARE(settings.value(QStringLiteral("search/remoteAutoRefreshMinutes")).toInt(), 0);

    // 内容索引开关：默认关闭，可持久化切换。
    QVERIFY(!controller.contentSearchEnabled());
    QVERIFY2(controller.setContentSearchEnabled(true, &error), qPrintable(error));
    QVERIFY(controller.contentSearchEnabled());
    QVERIFY(settings.value(QStringLiteral("search/contentEnabled")).toBool());
    QVERIFY2(controller.setContentSearchEnabled(false, &error), qPrintable(error));
    QVERIFY(!controller.contentSearchEnabled());
    QCOMPARE(settings.value(QStringLiteral("search/contentEnabled")).toBool(), false);
}

QTEST_GUILESS_MAIN(TestRemoteIndex)
#include "test_remoteindex.moc"
