#include "commands/PaneController.h"
#include "commands/QuickSearchController.h"
#include "domain/PaneState.h"
#include "domain/PreviewData.h"
#include "domain/SearchModels.h"
#include "services/filesystem/DirectoryLoader.h"
#include "services/preview/PreviewService.h"
#include "services/search/ContentIndexer.h"
#include "services/search/IndexStore.h"
#include "services/search/LocalScanner.h"
#include "services/search/MemoryIndex.h"
#include "services/search/SearchEngine.h"
#include "services/search/SearchService.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

#include <sqlite3.h>

#include <atomic>

using namespace miaolan;
using namespace miaolan::commands;
using namespace miaolan::domain;
using namespace miaolan::services;

namespace {

EntryRecord makeEntry(const QString &absPath, qint64 size, qint64 mtime, bool isDir = false,
                      qint64 sourceId = 1, SourceType type = SourceType::Local)
{
    EntryRecord entry;
    entry.sourceId = sourceId;
    entry.sourceType = type;
    entry.name = absPath.mid(absPath.lastIndexOf(QLatin1Char('/')) + 1);
    entry.absPath = absPath;
    entry.relPath = entry.name;
    entry.size = size;
    entry.mtime = mtime;
    entry.isDir = isDir;
    return entry;
}

void writeFile(const QString &path, const QByteArray &data)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile file(path);
    if (file.open(QIODevice::WriteOnly)) {
        file.write(data);
        file.close();
    }
}

} // namespace

class TestSearch : public QObject
{
    Q_OBJECT

private slots:
    void indexStorePersistenceAndChanges();
    void indexStoreRejectsNewerSchema();
    void memoryIndexSearchAndFilters();
    void memoryIndexDuplicatesAndSubtreeRemoval();
    void scannerScanExcludesAndStale();
    void scannerCancelAndEngineSync();
    void searchServiceIncrementalUpdates();
    void searchServiceAsyncQueryAndTruncation();
    void controllerQueryConfigAndReveal();
    void contentIndexingAndSearch();
};

void TestSearch::indexStorePersistenceAndChanges()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    const QString dbPath = temp.path() + QStringLiteral("/nested/index.db");

    IndexStore store(dbPath);
    QString error;
    QVERIFY2(store.open(&error), qPrintable(error));
    QCOMPARE(store.schemaVersion(), IndexStore::kSchemaVersion);

    SourceRecord source;
    source.type = SourceType::Local;
    source.root = temp.path();
    source.uri = QStringLiteral("file://%1").arg(temp.path());
    const qint64 sourceId = store.ensureSource(source);
    QVERIFY(sourceId > 0);
    QCOMPARE(store.ensureSource(source), sourceId);

    const QString dirPath = temp.path() + QStringLiteral("/docs");
    const QString childPath = dirPath + QStringLiteral("/a.txt");
    const QString grandPath = dirPath + QStringLiteral("/sub/b.txt");

    QVERIFY(store.upsertEntry(makeEntry(childPath, 5, 100, false, sourceId)));
    QVERIFY(store.upsertEntry(makeEntry(dirPath + QStringLiteral("/sub"), 0, 100, true, sourceId)));
    QVERIFY(store.upsertEntry(makeEntry(grandPath, 9, 100, false, sourceId)));
    QVERIFY(store.upsertEntry(makeEntry(dirPath, 0, 100, true, sourceId)));

    bool changed = true;
    QVERIFY(store.upsertEntryIfChanged(makeEntry(childPath, 5, 100, false, sourceId), &changed));
    QVERIFY(!changed);
    QVERIFY(store.upsertEntryIfChanged(makeEntry(childPath, 6, 100, false, sourceId), &changed));
    QVERIFY(changed);

    QVector<EntryRecord> children;
    QVERIFY(store.loadChildEntries(sourceId, dirPath, &children));
    QCOMPARE(children.size(), 2);
    for (const EntryRecord &entry : children) {
        QVERIFY(entry.absPath == childPath || entry.absPath == dirPath + QStringLiteral("/sub"));
    }

    QVector<ChangeRecord> changes;
    QVERIFY(store.loadChangesSince(0, &changes));
    QCOMPARE(changes.size(), 5);
    QCOMPARE(changes.first().op, ChangeOp::Upsert);

    // 目录删除：连同前缀子树一起清理，只记录一次 RemovePath。
    const qint64 beforeSeq = store.lastChangeSeq();
    QVERIFY(store.deleteEntryTree(sourceId, dirPath));
    QVector<EntryRecord> remaining;
    QVERIFY(store.loadEntries(&remaining));
    QVERIFY(remaining.isEmpty());
    QVERIFY(store.loadChangesSince(beforeSeq, &changes));
    QCOMPARE(changes.size(), 1);
    QCOMPARE(changes.first().op, ChangeOp::RemovePath);
    QCOMPARE(changes.first().absPath, dirPath);

    // 重新打开仍持久化 schema 与数据。
    QVERIFY(store.upsertEntry(makeEntry(childPath, 7, 200, false, sourceId)));
    store.close();
    IndexStore reopened(dbPath);
    QVERIFY2(reopened.open(&error), qPrintable(error));
    QCOMPARE(reopened.schemaVersion(), IndexStore::kSchemaVersion);
    EntryRecord loaded;
    QVERIFY(reopened.loadEntryByPath(childPath, &loaded));
    QCOMPARE(loaded.size, static_cast<qint64>(7));
    QCOMPARE(loaded.mtime, static_cast<qint64>(200));

    QVERIFY(reopened.pruneChangesBefore(reopened.lastChangeSeq()));
    changes.clear();
    QVERIFY(reopened.loadChangesSince(0, &changes));
    QVERIFY(changes.isEmpty());
}

void TestSearch::indexStoreRejectsNewerSchema()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    const QString dbPath = temp.path() + QStringLiteral("/future.db");

    sqlite3 *raw = nullptr;
    const QByteArray encoded = dbPath.toUtf8();
    QCOMPARE(sqlite3_open(encoded.constData(), &raw), SQLITE_OK);
    QCOMPARE(sqlite3_exec(raw, "PRAGMA user_version=99;", nullptr, nullptr, nullptr), SQLITE_OK);
    sqlite3_close(raw);

    IndexStore store(dbPath);
    QString error;
    QVERIFY(!store.open(&error));
    QVERIFY(error.contains(QStringLiteral("99")));
}

void TestSearch::memoryIndexSearchAndFilters()
{
    MemoryIndex index;
    QVector<EntryRecord> entries;
    entries.append(makeEntry(QStringLiteral("/r/report_final.pdf"), 1000, 500, false));
    entries.append(makeEntry(QStringLiteral("/r/my_report_draft.txt"), 200, 300, false));
    entries.append(makeEntry(QStringLiteral("/r/report_photo.png"), 5000, 800, false));
    entries.append(makeEntry(QStringLiteral("/r/alpha beta report.txt"), 100, 100, false));
    entries.append(makeEntry(QStringLiteral("/r/report_dir"), 0, 900, true));
    index.rebuild(entries);
    QCOMPARE(index.size(), 5);

    FilterSpec all;
    // 多词为“与”：report 与 pdf 必须同时出现在文件名中。
    FilterSpec pdf;
    pdf.typeCategory = QStringLiteral("documents");
    const QVector<SearchResult> docs = index.search(QStringLiteral("report pdf"), pdf, 10);
    QCOMPARE(docs.size(), 1);
    QCOMPARE(docs.first().name, QStringLiteral("report_final.pdf"));

    // 前缀匹配排在前缀/子串之前。
    const QVector<SearchResult> report = index.search(QStringLiteral("report"), all, 10);
    QCOMPARE(report.size(), 5);
    // 前缀命中（3 条）全部排在前缀之前，子串命中（2 条）随后；两组内部各自按名称排序。
    for (int i = 0; i < 3; ++i) {
        QVERIFY2(report.at(i).name.startsWith(QStringLiteral("report")),
                 qPrintable(report.at(i).name));
    }
    for (int i = 3; i < report.size(); ++i) {
        QVERIFY2(!report.at(i).name.startsWith(QStringLiteral("report")),
                 qPrintable(report.at(i).name));
    }
    QVERIFY(report.at(1).name.compare(report.at(2).name, Qt::CaseInsensitive) <= 0);
    QVERIFY(report.at(3).name.compare(report.at(4).name, Qt::CaseInsensitive) <= 0);

    // 引号内空格保留为一个整体。
    const QVector<SearchResult> phrase =
        index.search(QStringLiteral("\"alpha beta\""), all, 10);
    QCOMPARE(phrase.size(), 1);
    QCOMPARE(phrase.first().name, QStringLiteral("alpha beta report.txt"));

    // 类型分类。
    FilterSpec images;
    images.typeCategory = QStringLiteral("images");
    QCOMPARE(index.search(QStringLiteral("report"), images, 10).size(), 1);

    FilterSpec folders;
    folders.onlyFolders = true;
    QCOMPARE(index.search(QStringLiteral("report"), folders, 10).size(), 1);

    // 扩展名筛选（带点也能识别）。
    FilterSpec txt;
    txt.filterExtension = true;
    txt.extension = QStringLiteral(".TXT");
    const QVector<SearchResult> txtHits = index.search(QStringLiteral("report"), txt, 10);
    QCOMPARE(txtHits.size(), 2);

    // 大小/时间区间与目录前缀。
    FilterSpec big;
    big.minSize = 2000;
    big.maxSize = 6000;
    QCOMPARE(index.search(QStringLiteral("report"), big, 10).size(), 1);

    FilterSpec recent;
    recent.minMtime = 850;
    QCOMPARE(index.search(QStringLiteral("report"), recent, 10).size(), 1);

    FilterSpec prefix;
    prefix.pathPrefix = QStringLiteral("/r");
    QCOMPARE(index.search(QStringLiteral("report"), prefix, 10).size(), 5);
    prefix.pathPrefix = QStringLiteral("/other");
    QVERIFY(index.search(QStringLiteral("report"), prefix, 10).isEmpty());

    // 空关键词 + 限定前缀用于“在此目录下搜索”。
    FilterSpec browse;
    browse.pathPrefix = QStringLiteral("/r");
    QCOMPARE(index.search(QString(), browse, 10).size(), 5);
    FilterSpec limited;
    QCOMPARE(index.search(QString(), limited, 2).size(), 2);

    // 不存在的二元组直接返回空。
    QVERIFY(index.search(QStringLiteral("zzzz"), all, 10).isEmpty());
}

void TestSearch::memoryIndexDuplicatesAndSubtreeRemoval()
{
    MemoryIndex index;
    QVector<EntryRecord> entries;
    entries.append(makeEntry(QStringLiteral("/a/dup.txt"), 10, 1));
    entries.append(makeEntry(QStringLiteral("/b/dup.txt"), 10, 2));
    entries.append(makeEntry(QStringLiteral("/c/unique.txt"), 10, 3));
    entries.append(makeEntry(QStringLiteral("/a/sub/child.txt"), 4, 1));
    entries.append(makeEntry(QStringLiteral("/a/sub"), 0, 1, true));
    index.rebuild(entries);

    FilterSpec filter;
    const QVector<SearchResult> dup = index.findDuplicates(filter, 100);
    QCOMPARE(dup.size(), 2);
    for (const SearchResult &r : dup) {
        QCOMPARE(r.name, QStringLiteral("dup.txt"));
    }

    index.removeByPath(QStringLiteral("/a/sub"));
    QCOMPARE(index.size(), 3);
    QVERIFY(index.search(QStringLiteral("child"), filter, 10).isEmpty());
    QVERIFY(index.search(QStringLiteral("dup"), filter, 10).size() == 2);

    index.upsert(makeEntry(QStringLiteral("/b/dup.txt"), 99, 9));
    QCOMPARE(index.size(), 3);
    const QVector<SearchResult> after = index.search(QStringLiteral("dup"), filter, 10);
    QCOMPARE(after.size(), 2);
    int updated = -1;
    for (int i = 0; i < after.size(); ++i) {
        if (after.at(i).absPath == QStringLiteral("/b/dup.txt")) {
            updated = i;
        }
    }
    QVERIFY(updated >= 0);
    QCOMPARE(after.at(updated).size, static_cast<qint64>(99));

    index.removeBySource(1);
    QCOMPARE(index.size(), 0);
}

void TestSearch::scannerScanExcludesAndStale()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    const QString root = temp.path() + QStringLiteral("/root");
    writeFile(root + QStringLiteral("/a.txt"), "hello");
    writeFile(root + QStringLiteral("/b.md"), "# title");
    writeFile(root + QStringLiteral("/dir/c.txt"), "ccc");
    writeFile(root + QStringLiteral("/node_modules/x.js"), "x");
    writeFile(root + QStringLiteral("/.hidden/h.txt"), "h");
    writeFile(root + QStringLiteral("/skipme/s.txt"), "s");

    IndexStore store(temp.path() + QStringLiteral("/data/index.db"));
    QString error;
    QVERIFY2(store.open(&error), qPrintable(error));

    QStringList excludes = LocalScanner::defaultExcludes();
    excludes.append(QStringLiteral("skipme"));
    LocalScanner scanner;
    ScanReport report = scanner.scan(&store, QStringList{root}, excludes, nullptr, nullptr);
    QVERIFY2(report.error.isEmpty(), qPrintable(report.error));
    QVERIFY(!report.cancelled);
    QCOMPARE(report.scanned, 4); // a.txt, b.md, dir, dir/c.txt
    QCOMPARE(report.changed, 4);

    SearchEngine engine(&store);
    QVERIFY2(engine.rebuild(&error), qPrintable(error));
    QCOMPARE(engine.indexedCount(), 4);
    FilterSpec all;
    QVERIFY(engine.search(QStringLiteral("x.js"), all, 10).isEmpty());
    QVERIFY(engine.search(QStringLiteral("h.txt"), all, 10).isEmpty());
    QVERIFY(engine.search(QStringLiteral("s.txt"), all, 10).isEmpty());
    QCOMPARE(engine.search(QStringLiteral("c.txt"), all, 10).size(), 1);

    // 无变化重扫：不产生写入。
    report = scanner.scan(&store, QStringList{root}, excludes, nullptr, nullptr);
    QVERIFY2(report.error.isEmpty(), qPrintable(report.error));
    QCOMPARE(report.scanned, 4);
    QCOMPARE(report.changed, 0);
    QVERIFY(engine.syncChanges(&error));

    // 新增文件 → 1 项变更；删除文件 → 清理过期条目并同步内存索引。
    writeFile(root + QStringLiteral("/dir/new.txt"), "new");
    report = scanner.scan(&store, QStringList{root}, excludes, nullptr, nullptr);
    QCOMPARE(report.scanned, 5);
    QVERIFY(report.changed >= 1); // 新文件 + 目录自身 mtime 变化
    QVERIFY(engine.syncChanges(&error));
    QCOMPARE(engine.indexedCount(), 5);
    QCOMPARE(engine.search(QStringLiteral("new.txt"), all, 10).size(), 1);

    QVERIFY(QFile::remove(root + QStringLiteral("/a.txt")));
    report = scanner.scan(&store, QStringList{root}, excludes, nullptr, nullptr);
    // changed 只统计写入（新增/更新）；清理过期条目不计入，但索引条目数应随之减少。
    QCOMPARE(report.changed, 0);
    QVERIFY(engine.syncChanges(&error));
    QCOMPARE(engine.indexedCount(), 4);
    QVERIFY(engine.search(QStringLiteral("a.txt"), all, 10).isEmpty());

    // 取消标志预先置位：扫描立即中止且不报错。
    std::atomic_bool cancel{true};
    report = scanner.scan(&store, QStringList{root}, excludes, &cancel, nullptr);
    QVERIFY(report.cancelled);
    QVERIFY(report.error.isEmpty());
    QCOMPARE(report.scanned, 0);
}

void TestSearch::scannerCancelAndEngineSync()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    const QString root = temp.path() + QStringLiteral("/root");
    writeFile(root + QStringLiteral("/one.txt"), "1");

    IndexStore store(temp.path() + QStringLiteral("/data/index.db"));
    QString error;
    QVERIFY2(store.open(&error), qPrintable(error));
    LocalScanner scanner;

    std::atomic_bool progressSeen{false};
    ScanReport report = scanner.scan(
        &store, QStringList{root}, LocalScanner::defaultExcludes(), nullptr,
        [&progressSeen](int, const QString &) { progressSeen.store(true); });
    QVERIFY(report.error.isEmpty());
    QVERIFY(progressSeen.load());

    SearchEngine engine(&store);
    QVERIFY2(engine.rebuild(&error), qPrintable(error));
    QCOMPARE(engine.indexedCount(), 1);

    // 增量刷新目录：新增与删除直接反映到引擎。
    writeFile(root + QStringLiteral("/sub/two.txt"), "22");
    writeFile(root + QStringLiteral("/three.txt"), "333");
    QVector<SourceRecord> sources;
    QVERIFY(store.loadSources(&sources));
    QCOMPARE(sources.size(), 1);
    const qint64 sourceId = sources.first().id;
    QVERIFY(scanner.refreshDirectory(&store, sourceId, root, root,
                                     LocalScanner::defaultExcludes(), nullptr));
    // 新出现的子目录需要刷新其自身才能看到内部文件。
    QVERIFY(scanner.refreshDirectory(&store, sourceId, root, root + QStringLiteral("/sub"),
                                     LocalScanner::defaultExcludes(), nullptr));
    QVERIFY(engine.syncChanges(&error));
    QCOMPARE(engine.search(QStringLiteral("two.txt"), FilterSpec(), 10).size(), 1);
    QCOMPARE(engine.search(QStringLiteral("three.txt"), FilterSpec(), 10).size(), 1);

    // 删除目录：树内条目全部清理。
    QDir(root + QStringLiteral("/sub")).removeRecursively();
    QVERIFY(scanner.refreshDirectory(&store, sourceId, root, root,
                                     LocalScanner::defaultExcludes(), nullptr));
    QVERIFY(engine.syncChanges(&error));
    QVERIFY(engine.search(QStringLiteral("two.txt"), FilterSpec(), 10).isEmpty());
    QVERIFY(engine.search(QStringLiteral("sub"), FilterSpec(), 10).isEmpty());
}

void TestSearch::searchServiceIncrementalUpdates()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    const QString root = temp.path() + QStringLiteral("/root");
    writeFile(root + QStringLiteral("/alpha.txt"), "alpha");
    writeFile(root + QStringLiteral("/docs/beta_report.pdf"), "beta");
    writeFile(root + QStringLiteral("/docs/gamma.png"), "gamma");

    SearchService service(temp.path() + QStringLiteral("/data"));
    QSignalSpy finished(&service, &SearchService::scanFinished);
    QSignalSpy ready(&service, &SearchService::indexReady);
    QVERIFY(service.start(QStringList{root}, SearchService::defaultExcludes()));
    QVERIFY2(QTest::qWaitFor([&finished]() { return finished.count() > 0; }, 15000),
             "首次扫描未在超时内完成");
    const QList<QVariant> args = finished.takeFirst();
    QVERIFY2(args.at(1).toString().isEmpty(), qPrintable(args.at(1).toString()));
    QVERIFY(!args.at(2).toBool());
    QVERIFY(ready.count() >= 1);
    QVERIFY(service.isReady());
    QCOMPARE(service.indexedCount(), 4); // alpha.txt, docs, beta_report.pdf, gamma.png

    FilterSpec all;
    QCOMPARE(service.searchSync(QStringLiteral("report"), all).size(), 1);
    FilterSpec images;
    images.typeCategory = QStringLiteral("images");
    QCOMPARE(service.searchSync(QStringLiteral("gamma"), images).size(), 1);
    FilterSpec prefix;
    prefix.pathPrefix = root + QStringLiteral("/docs");
    const QVector<SearchResult> prefixed = service.searchSync(QString(), prefix);
    QCOMPARE(prefixed.size(), 3);

    // inotify 增量：普通新增文件。
    writeFile(root + QStringLiteral("/added.txt"), "added");
    QVERIFY2(QTest::qWaitFor(
                 [&service]() { return service.searchSync(QStringLiteral("added.txt"), FilterSpec()).size() == 1; },
                 10000),
             "新增文件未进入索引");

    // 新增多级目录：应递归补全子树。
    writeFile(root + QStringLiteral("/deep/inner/note.txt"), "note");
    QVERIFY2(QTest::qWaitFor(
                 [&service]() { return service.searchSync(QStringLiteral("note.txt"), FilterSpec()).size() == 1; },
                 10000),
             "新目录内文件未进入索引");

    // 删除文件。
    QVERIFY(QFile::remove(root + QStringLiteral("/added.txt")));
    QVERIFY2(QTest::qWaitFor(
                 [&service]() { return service.searchSync(QStringLiteral("added.txt"), FilterSpec()).isEmpty(); },
                 10000),
             "删除文件未从索引移除");

    // 目录改名：旧路径条目清空、新路径子树重建。
    QVERIFY(QDir().rename(root + QStringLiteral("/deep"), root + QStringLiteral("/moved")));
    QVERIFY2(QTest::qWaitFor(
                 [&service, &root]() {
                     return service.searchSync(QStringLiteral("note.txt"), FilterSpec()).size() == 1
                            && service.searchSync(QStringLiteral("moved"), FilterSpec()).size() >= 1
                            && service.searchSync(QStringLiteral("deep"), FilterSpec()).isEmpty();
                 },
                 10000),
             "目录改名后索引未同步");
    const QVector<SearchResult> note = service.searchSync(QStringLiteral("note.txt"), FilterSpec());
    QCOMPARE(note.size(), 1);
    QCOMPARE(note.first().absPath, root + QStringLiteral("/moved/inner/note.txt"));

    service.stop();
}

void TestSearch::searchServiceAsyncQueryAndTruncation()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    const QString root = temp.path() + QStringLiteral("/root");
    writeFile(root + QStringLiteral("/one.txt"), "1");
    writeFile(root + QStringLiteral("/two.txt"), "2");
    writeFile(root + QStringLiteral("/three.txt"), "3");

    SearchService service(temp.path() + QStringLiteral("/data"));
    QSignalSpy finished(&service, &SearchService::scanFinished);
    QVERIFY(service.start(QStringList{root}));
    QVERIFY(QTest::qWaitFor([&finished]() { return finished.count() > 0; }, 15000));

    QSignalSpy searchSpy(&service, &SearchService::searchFinished);
    const quint64 requestId = service.requestSearch(QStringLiteral("two"), FilterSpec());
    QVERIFY(QTest::qWaitFor([&searchSpy]() { return searchSpy.count() > 0; }, 5000));
    const QList<QVariant> args = searchSpy.takeFirst();
    QCOMPARE(args.at(0).toULongLong(), requestId);
    const QVector<SearchResult> results = args.at(1).value<QVector<SearchResult>>();
    QCOMPARE(results.size(), 1);
    QCOMPARE(results.first().name, QStringLiteral("two.txt"));
    QVERIFY(!args.at(2).toBool());
    QVERIFY(args.at(3).toLongLong() >= 0);

    // 限制 2 条时 truncated 为真；空关键词返回范围内全部条目。
    const quint64 second = service.requestSearch(QString(), FilterSpec(), 2);
    QVERIFY(QTest::qWaitFor([&searchSpy]() { return searchSpy.count() > 0; }, 5000));
    const QList<QVariant> secondArgs = searchSpy.takeFirst();
    QCOMPARE(secondArgs.at(0).toULongLong(), second);
    QCOMPARE(secondArgs.at(1).value<QVector<SearchResult>>().size(), 2);
    QVERIFY(secondArgs.at(2).toBool());

    service.stop();
}

void TestSearch::controllerQueryConfigAndReveal()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    const QString root = temp.path() + QStringLiteral("/root");
    writeFile(root + QStringLiteral("/alpha.txt"), "hello");
    writeFile(root + QStringLiteral("/beta.pdf"), "pdf");
    const QString dataDir = temp.path() + QStringLiteral("/data");

    SearchService service(dataDir);
    QSignalSpy scanSpy(&service, &SearchService::scanFinished);
    QVERIFY(service.start(QStringList{root}, SearchService::defaultExcludes()));
    QVERIFY(QTest::qWaitFor([&scanSpy]() { return scanSpy.count() > 0; }, 15000));

    PreviewService preview;
    QuickSearchController controller(&service, &preview, nullptr);
    QSignalSpy resultsSpy(&controller, &QuickSearchController::resultsChanged);
    controller.search(QStringLiteral("alpha"), FilterSpec());
    QVERIFY(QTest::qWaitFor([&resultsSpy]() { return resultsSpy.count() > 0; }, 5000));
    QCOMPARE(controller.results().size(), 1);
    QCOMPARE(controller.results().first().name, QStringLiteral("alpha.txt"));

    const QStringList invalid = controller.invalidRoots({root, root + QStringLiteral("/missing")});
    QCOMPARE(invalid.size(), 1);
    QVERIFY(invalid.first().endsWith(QStringLiteral("/missing")));

    // 无设置存储时 saveConfig 仍应更新服务配置并触发重扫；空行/重复排除项被清理。
    const int scansBefore = scanSpy.count();
    QVERIFY(controller.saveConfig(QStringList{root},
                                  QStringList{QStringLiteral("build"), QStringLiteral("  "),
                                              QStringLiteral("build")}));
    QVERIFY(QTest::qWaitFor([&scanSpy, scansBefore]() { return scanSpy.count() > scansBefore; },
                            15000));
    QCOMPARE(controller.roots(), QStringList{root});
    QCOMPARE(controller.excludes(), QStringList{QStringLiteral("build")});
    QVERIFY(!controller.saveConfig(QStringList(), QStringList()));

    QSignalSpy previewSpy(&controller, &QuickSearchController::previewChanged);
    controller.previewPath(root + QStringLiteral("/alpha.txt"));
    QVERIFY(QTest::qWaitFor([&previewSpy]() { return previewSpy.count() > 0; }, 5000));
    const PreviewData previewData = previewSpy.last().at(0).value<PreviewData>();
    QCOMPARE(static_cast<int>(previewData.kind), static_cast<int>(PreviewKind::Text));
    QVERIFY(previewData.text.contains(QStringLiteral("hello")));

    // 面板定位：打开父目录并在加载完成后选中目标。
    DirectoryLoader loader;
    PaneState paneState;
    PaneController pane(&loader, paneState);
    pane.openPath(temp.path());
    QVERIFY(QTest::qWaitFor(
        [&pane, &temp]() {
            return pane.currentTab().path == temp.path() && !pane.isLoading();
        },
        5000));
    QVERIFY(!pane.selectedNames().contains(QStringLiteral("alpha.txt")));
    QVERIFY(pane.revealPath(root + QStringLiteral("/alpha.txt")));
    QVERIFY(QTest::qWaitFor(
        [&pane]() { return pane.selectedNames().contains(QStringLiteral("alpha.txt")); }, 5000));
    QCOMPARE(pane.currentTab().path, root);
    QCOMPARE(pane.selectedPaths(), QStringList{root + QStringLiteral("/alpha.txt")});

    // 同目录再次定位：直接选中。
    pane.clearSelection();
    QVERIFY(pane.revealPath(root + QStringLiteral("/beta.pdf")));
    QCOMPARE(pane.selectedPaths(), QStringList{root + QStringLiteral("/beta.pdf")});
}

void TestSearch::contentIndexingAndSearch()
{
    // 文本类型识别与解码：UTF-8 / BOM / GB18030 回退 / 二进制拒绝。
    QVERIFY(ContentIndexer::isTextFile(QStringLiteral("/a/notes.txt")));
    QVERIFY(ContentIndexer::isTextFile(QStringLiteral("README.md")));
    QVERIFY(ContentIndexer::isTextFile(QStringLiteral("/a/Makefile")));
    QVERIFY(!ContentIndexer::isTextFile(QStringLiteral("/a/photo.png")));
    QVERIFY(!ContentIndexer::isTextFile(QStringLiteral("/a/archive.zip")));
    QVERIFY(!ContentIndexer::isTextFile(QString()));
    const QByteArray withNul("hello\0world", 11);
    QVERIFY(ContentIndexer::decodeText(withNul).isEmpty());
    QCOMPARE(ContentIndexer::decodeText(QStringLiteral("中文内容\n").toUtf8()),
             QStringLiteral("中文内容\n"));
    const QByteArray gbk("\xD6\xD0\xCE\xC4", 4);
    QCOMPARE(ContentIndexer::decodeText(gbk), QStringLiteral("中文"));
    const QByteArray bom("\xEF\xBB\xBFhello", 8);
    QCOMPARE(ContentIndexer::decodeText(bom), QStringLiteral("hello"));
    QVERIFY(ContentIndexer::decodeText(QByteArray()).isEmpty());

    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    const QString root = temp.path() + QStringLiteral("/root");
    writeFile(root + QStringLiteral("/合同.txt"),
              QStringLiteral("甲方与乙方签订的采购合同\n金额：100 万元\n").toUtf8());
    writeFile(root + QStringLiteral("/readme.md"),
              QByteArray("# Notice\nThis is a CONTRACT draft about invoice payment\n"));
    writeFile(root + QStringLiteral("/image.png"), QByteArray("\x89PNG\r\n\x1a\n\0\0", 10));
    writeFile(root + QStringLiteral("/big.txt"), QByteArray(1200 * 1024, 'a'));

    IndexStore store(temp.path() + QStringLiteral("/content.db"));
    QString error;
    QVERIFY2(store.open(&error), qPrintable(error));
    QCOMPARE(store.schemaVersion(), 2);

    LocalScanner scanner;
    const ScanReport scan = scanner.scan(&store, QStringList{root},
                                         LocalScanner::defaultExcludes(), nullptr, {});
    QVERIFY2(scan.error.isEmpty(), qPrintable(scan.error));
    // 远程伪路径不参与内容索引。
    EntryRecord remoteEntry = makeEntry(QStringLiteral("remote://conn/a.txt"), 3, 100);
    remoteEntry.sourceType = SourceType::Ftp;
    QVERIFY(store.upsertEntry(remoteEntry));

    const ContentIndexReport first = ContentIndexer::indexPending(&store, nullptr);
    QCOMPARE(first.indexed, 2);
    QCOMPARE(first.skipped, 1);
    QCOMPARE(first.failed, 0);
    QCOMPARE(store.contentRowCount(), 3);
    // 已处理条目不再重复索引（占位行 mtime 与条目一致）。
    const ContentIndexReport second = ContentIndexer::indexPending(&store, nullptr);
    QCOMPARE(second.indexed, 0);
    QCOMPARE(second.skipped, 0);
    QCOMPARE(second.failed, 0);

    // 内容查询：中文子串、ASCII 大小写不敏感、多词与关系、通配符按字面、limit 与空词。
    QCOMPARE(store.searchContent(QStringList{QStringLiteral("采购合同")}, 10).size(), 1);
    QVERIFY(store.searchContent(QStringList{QStringLiteral("采购合同")}, 10).at(0).endsWith(
        QStringLiteral("合同.txt")));
    QCOMPARE(store.searchContent(QStringList{QStringLiteral("contract")}, 10).size(), 1);
    QCOMPARE(store.searchContent(QStringList{QStringLiteral("CONTRACT")}, 10).size(), 1);
    QCOMPARE(store.searchContent(QStringList{QStringLiteral("invoice"), QStringLiteral("contract")},
                                 10)
                 .size(),
             1);
    QCOMPARE(store.searchContent(QStringList{QStringLiteral("invoice"), QStringLiteral("采购")}, 10)
                 .size(),
             0);
    QCOMPARE(store.searchContent(QStringList{QStringLiteral("100%")}, 10).size(), 0);
    QCOMPARE(store.searchContent(QStringList{QStringLiteral("合同")}, 1).size(), 1);
    QVERIFY(store.searchContent(QStringList{QStringLiteral("   ")}, 10).isEmpty());
    QVERIFY(store.searchContent(QStringList{QStringLiteral("合同")}, 0).isEmpty());

    // 引擎合并：仅内容命中值时需开启 searchContent；受其它筛选约束。
    SearchEngine engine(&store);
    QVERIFY2(engine.rebuild(&error), qPrintable(error));
    FilterSpec filter;
    QVERIFY(engine.search(QStringLiteral("采购合同"), filter, 100).isEmpty());
    filter.searchContent = true;
    const QVector<SearchResult> hits = engine.search(QStringLiteral("采购合同"), filter, 100);
    QCOMPARE(hits.size(), 1);
    QCOMPARE(hits.at(0).name, QStringLiteral("合同.txt"));
    QCOMPARE(hits.at(0).sourceType, SourceType::Local);

    FilterSpec imageFilter = filter;
    imageFilter.typeCategory = QStringLiteral("images");
    QVERIFY(engine.search(QStringLiteral("采购合同"), imageFilter, 100).isEmpty());

    // 文件名命中和内容命中去重合并：文件名命中排在前面。
    writeFile(root + QStringLiteral("/采购合同说明.md"), QByteArray("unrelated body"));
    QVERIFY(scanner.scan(&store, QStringList{root}, LocalScanner::defaultExcludes(), nullptr, {})
                .error.isEmpty());
    QVERIFY(engine.syncChanges(&error));
    QCOMPARE(ContentIndexer::indexPending(&store, nullptr).indexed, 1);
    const QVector<SearchResult> merged = engine.search(QStringLiteral("采购合同"), filter, 100);
    QCOMPARE(merged.size(), 2);
    QCOMPARE(merged.at(0).name, QStringLiteral("采购合同说明.md"));
    QCOMPARE(merged.at(1).name, QStringLiteral("合同.txt"));

    // 文件内容与 mtime 变化后只重建该条目内容。
    writeFile(root + QStringLiteral("/合同.txt"), QStringLiteral("补充协议内容 updated\n").toUtf8());
    {
        QFile file(root + QStringLiteral("/合同.txt"));
        QVERIFY(file.open(QIODevice::ReadWrite));
        file.setFileTime(QDateTime::currentDateTime().addSecs(60),
                         QFileDevice::FileModificationTime);
    }
    QVERIFY(scanner.scan(&store, QStringList{root}, LocalScanner::defaultExcludes(), nullptr, {})
                .error.isEmpty());
    QCOMPARE(ContentIndexer::indexPending(&store, nullptr).indexed, 1);
    QCOMPARE(store.searchContent(QStringList{QStringLiteral("补充协议")}, 10).size(), 1);
    QVERIFY(store.searchContent(QStringList{QStringLiteral("采购合同")}, 10).isEmpty());

    // 删除条目后内容行随之清理。
    EntryRecord target;
    QVERIFY(store.loadEntryByPath(root + QStringLiteral("/合同.txt"), &target));
    QVERIFY(store.deleteEntryByPath(target.sourceId, target.absPath));
    QCOMPARE(store.contentRowCount(), 3);
    QVERIFY(store.searchContent(QStringList{QStringLiteral("补充协议")}, 10).isEmpty());
    QVERIFY(store.clearContent());
    QCOMPARE(store.contentRowCount(), 0);
}

QTEST_GUILESS_MAIN(TestSearch)
#include "test_search.moc"
