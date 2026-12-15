#include "commands/FindToolsController.h"
#include "domain/DuplicateModels.h"
#include "domain/FindModels.h"
#include "domain/SearchModels.h"
#include "services/search/DuplicateFinder.h"
#include "services/search/RecursiveFinder.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSignalSpy>
#include <QStringList>
#include <QTemporaryDir>
#include <QVector>
#include <QtTest>

using namespace miaolan;
using namespace miaolan::domain;
using namespace miaolan::services;

namespace {

bool writeFile(const QString &path, const QByteArray &data)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        return false;
    }
    return file.write(data) == data.size();
}

QStringList collectBatchNames(const QSignalSpy &batchSpy)
{
    QStringList names;
    for (const QList<QVariant> &args : batchSpy) {
        const QVector<SearchResult> chunk = args.at(1).value<QVector<SearchResult>>();
        for (const SearchResult &result : chunk) {
            names.append(result.name);
        }
    }
    names.sort();
    return names;
}

} // namespace

class TestFind : public QObject
{
    Q_OBJECT

private slots:
    void recursiveFinderPatternsFiltersAndExcludes();
    void recursiveFinderInvalidAndTruncation();
    void duplicateFinderGroupsAndLargeFiles();
    void duplicateFinderInvalidRoot();
    void findToolsControllerForwarding();
};

void TestFind::recursiveFinderPatternsFiltersAndExcludes()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    const QString root = temp.path() + QStringLiteral("/root");
    QVERIFY(writeFile(root + QStringLiteral("/a.txt"), "a"));
    QVERIFY(writeFile(root + QStringLiteral("/b.log"), "bb"));
    QVERIFY(writeFile(root + QStringLiteral("/Keep.txt"), "cc"));
    QVERIFY(writeFile(root + QStringLiteral("/sub/c.txt"), "ddd"));
    QVERIFY(writeFile(root + QStringLiteral("/sub/pic.png"), "png"));
    QVERIFY(writeFile(root + QStringLiteral("/.hidden/h.txt"), "h"));
    QVERIFY(writeFile(root + QStringLiteral("/build/d.txt"), "d"));
    QVERIFY(writeFile(root + QStringLiteral("/skip/e.txt"), "e"));

    RecursiveFinder finder;
    QSignalSpy batchSpy(&finder, &RecursiveFinder::batchReady);
    QSignalSpy finishedSpy(&finder, &RecursiveFinder::finished);
    QSignalSpy failedSpy(&finder, &RecursiveFinder::failed);

    RecursiveQuery query;
    query.directory = root;
    query.namePattern = QStringLiteral("*.txt");
    QVERIFY(finder.start(query) > 0);
    QVERIFY(QTest::qWaitFor([&finishedSpy]() { return finishedSpy.count() > 0; }, 5000));
    QCOMPARE(failedSpy.count(), 0);
    // 默认排除隐藏目录、build 等，但 skip 尚未排除，e.txt 应命中。
    QCOMPARE(collectBatchNames(batchSpy),
             (QStringList{QStringLiteral("Keep.txt"), QStringLiteral("a.txt"),
                          QStringLiteral("c.txt"), QStringLiteral("e.txt")}));
    QCOMPARE(finishedSpy.last().at(1).toInt(), 4);
    QVERIFY(!finishedSpy.last().at(2).toBool());
    QVERIFY(!finishedSpy.last().at(3).toBool());

    // 正则模式：只匹配文件名整体。
    batchSpy.clear();
    finishedSpy.clear();
    query.namePattern = QStringLiteral("^c\\.txt$");
    query.regexMode = true;
    QVERIFY(finder.start(query) > 0);
    QVERIFY(QTest::qWaitFor([&finishedSpy]() { return finishedSpy.count() > 0; }, 5000));
    QCOMPARE(collectBatchNames(batchSpy), (QStringList{QStringLiteral("c.txt")}));

    // 子串模式默认不区分大小写；区分大小写时 "keep" 不匹配 "Keep.txt"。
    batchSpy.clear();
    finishedSpy.clear();
    query.regexMode = false;
    query.namePattern = QStringLiteral("keep");
    query.caseSensitive = true;
    QVERIFY(finder.start(query) > 0);
    QVERIFY(QTest::qWaitFor([&finishedSpy]() { return finishedSpy.count() > 0; }, 5000));
    QCOMPARE(collectBatchNames(batchSpy), QStringList());
    QCOMPARE(finishedSpy.last().at(1).toInt(), 0);

    batchSpy.clear();
    finishedSpy.clear();
    query.caseSensitive = false;
    QVERIFY(finder.start(query) > 0);
    QVERIFY(QTest::qWaitFor([&finishedSpy]() { return finishedSpy.count() > 0; }, 5000));
    QCOMPARE(collectBatchNames(batchSpy), (QStringList{QStringLiteral("Keep.txt")}));

    // 类型筛选：空名称模式 + 图片分类。
    batchSpy.clear();
    finishedSpy.clear();
    query.namePattern.clear();
    query.filter.typeCategory = QStringLiteral("images");
    QVERIFY(finder.start(query) > 0);
    QVERIFY(QTest::qWaitFor([&finishedSpy]() { return finishedSpy.count() > 0; }, 5000));
    QCOMPARE(collectBatchNames(batchSpy), (QStringList{QStringLiteral("pic.png")}));

    // 自定义排除规则：默认排除 + 追加 skip。
    batchSpy.clear();
    finishedSpy.clear();
    query.filter = FilterSpec();
    query.namePattern = QStringLiteral("*.txt");
    query.excludes = commands::FindToolsController::defaultExcludes();
    query.excludes.append(QStringLiteral("skip"));
    QVERIFY(finder.start(query) > 0);
    QVERIFY(QTest::qWaitFor([&finishedSpy]() { return finishedSpy.count() > 0; }, 5000));
    QCOMPARE(collectBatchNames(batchSpy),
             (QStringList{QStringLiteral("Keep.txt"), QStringLiteral("a.txt"),
                          QStringLiteral("c.txt")}));
}

void TestFind::recursiveFinderInvalidAndTruncation()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    const QString root = temp.path() + QStringLiteral("/root");
    QVERIFY(writeFile(root + QStringLiteral("/a.txt"), "a"));
    QVERIFY(writeFile(root + QStringLiteral("/b.txt"), "b"));
    QVERIFY(writeFile(root + QStringLiteral("/sub/c.txt"), "c"));

    RecursiveFinder finder;
    QSignalSpy batchSpy(&finder, &RecursiveFinder::batchReady);
    QSignalSpy finishedSpy(&finder, &RecursiveFinder::finished);
    QSignalSpy failedSpy(&finder, &RecursiveFinder::failed);

    RecursiveQuery query;
    query.directory = temp.path() + QStringLiteral("/missing");
    QVERIFY(finder.start(query) > 0);
    QCOMPARE(failedSpy.count(), 1);
    QCOMPARE(finishedSpy.count(), 0);

    query.directory = root;
    query.regexMode = true;
    query.namePattern = QStringLiteral("(");
    QVERIFY(finder.start(query) > 0);
    QCOMPARE(failedSpy.count(), 2);
    QVERIFY(!failedSpy.last().at(1).toString().isEmpty());

    // 达到结果上限：截断标记为真，只返回上限条数。
    query.regexMode = false;
    query.namePattern = QStringLiteral("*.txt");
    query.maxResults = 1;
    QVERIFY(finder.start(query) > 0);
    QVERIFY(QTest::qWaitFor([&finishedSpy]() { return finishedSpy.count() > 0; }, 5000));
    const QStringList names = collectBatchNames(batchSpy);
    QCOMPARE(names.size(), 1);
    QCOMPARE(finishedSpy.last().at(1).toInt(), 1);
    QVERIFY(!finishedSpy.last().at(2).toBool());
    QVERIFY(finishedSpy.last().at(3).toBool());
    QVERIFY(!finder.isRunning());
}

void TestFind::duplicateFinderGroupsAndLargeFiles()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    const QString root = temp.path() + QStringLiteral("/dups");
    QVERIFY(writeFile(root + QStringLiteral("/d1/a.bin"), "hello world"));
    QVERIFY(writeFile(root + QStringLiteral("/d2/b.bin"), "hello world"));
    QVERIFY(writeFile(root + QStringLiteral("/d2/c.bin"), "hello world"));
    QVERIFY(writeFile(root + QStringLiteral("/d1/x.txt"), "abc"));
    QVERIFY(writeFile(root + QStringLiteral("/d1/y.txt"), "abd"));
    QVERIFY(writeFile(root + QStringLiteral("/empty1.dat"), QByteArray()));
    QVERIFY(writeFile(root + QStringLiteral("/empty2.dat"), QByteArray()));
    QVERIFY(writeFile(root + QStringLiteral("/node_modules/z.bin"), "hello world"));

    // 超过 4KB 的文件：头 4KB 相同但尾部不同，不应分到同一组。
    QByteArray big(10000, 'A');
    QByteArray bigTail = big;
    bigTail[9999] = 'B';
    QVERIFY(writeFile(root + QStringLiteral("/big/one.dat"), big));
    QVERIFY(writeFile(root + QStringLiteral("/big/two.dat"), big));
    QVERIFY(writeFile(root + QStringLiteral("/big/three.dat"), bigTail));

    DuplicateFinder finder;
    QSignalSpy finishedSpy(&finder, &DuplicateFinder::finished);
    QSignalSpy failedSpy(&finder, &DuplicateFinder::failed);
    DuplicateQuery query;
    query.roots = QStringList{root};
    QVERIFY(finder.start(query) > 0);
    QVERIFY(QTest::qWaitFor([&finishedSpy]() { return finishedSpy.count() > 0; }, 10000));
    QCOMPARE(failedSpy.count(), 0);
    QVERIFY(!finishedSpy.last().at(3).toBool());

    const QVector<DuplicateGroup> groups =
        finishedSpy.last().at(1).value<QVector<DuplicateGroup>>();
    QCOMPARE(groups.size(), 2);
    QCOMPARE(finishedSpy.last().at(2).toInt(), 8); // 空文件跳过、node_modules 默认排除

    // 最大的重复组在前：两份 10KB 文件，完整哈希与原文一致，尾部不同的第三份不入选。
    QCOMPARE(groups.at(0).size, qint64(10000));
    QCOMPARE(groups.at(0).files.size(), 2);
    QCOMPARE(groups.at(0).hash,
             QString::fromLatin1(
                 QCryptographicHash::hash(big, QCryptographicHash::Sha256).toHex()));
    QCOMPARE(groups.at(0).files.at(0).absPath, root + QStringLiteral("/big/one.dat"));
    QCOMPARE(groups.at(0).files.at(1).absPath, root + QStringLiteral("/big/two.dat"));

    // 短文件组：3 份 "hello world"（11 字节），小于 4KB 时头哈希即完整哈希。
    QCOMPARE(groups.at(1).size, qint64(11));
    QCOMPARE(groups.at(1).files.size(), 3);
    QCOMPARE(groups.at(1).hash,
             QString::fromLatin1(QCryptographicHash::hash(QByteArrayLiteral("hello world"),
                                                          QCryptographicHash::Sha256)
                                     .toHex()));
    QVERIFY(groups.at(1).files.at(0).absPath.endsWith(QStringLiteral("/d1/a.bin")));
    QVERIFY(groups.at(1).files.at(1).absPath.endsWith(QStringLiteral("/d2/b.bin")));
    QVERIFY(groups.at(1).files.at(2).absPath.endsWith(QStringLiteral("/d2/c.bin")));
}

void TestFind::duplicateFinderInvalidRoot()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    DuplicateFinder finder;
    QSignalSpy failedSpy(&finder, &DuplicateFinder::failed);
    QSignalSpy finishedSpy(&finder, &DuplicateFinder::finished);
    DuplicateQuery query;
    query.roots = QStringList{temp.path() + QStringLiteral("/missing")};
    QVERIFY(finder.start(query) > 0);
    QCOMPARE(failedSpy.count(), 1);
    QCOMPARE(finishedSpy.count(), 0);

    query.roots.clear();
    QVERIFY(finder.start(query) > 0);
    QCOMPARE(failedSpy.count(), 2);
}

void TestFind::findToolsControllerForwarding()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    const QString root = temp.path() + QStringLiteral("/root");
    QVERIFY(writeFile(root + QStringLiteral("/a.txt"), "a"));
    QVERIFY(writeFile(root + QStringLiteral("/sub/b.txt"), "b"));
    QVERIFY(writeFile(root + QStringLiteral("/dup1.bin"), "same"));
    QVERIFY(writeFile(root + QStringLiteral("/dup2.bin"), "same"));

    commands::FindToolsController controller;
    QSignalSpy recursiveDone(&controller, &commands::FindToolsController::recursiveFinished);
    QSignalSpy duplicateDone(&controller, &commands::FindToolsController::duplicateFinished);
    QSignalSpy recursiveFailed(&controller, &commands::FindToolsController::recursiveFailed);

    RecursiveQuery missing;
    missing.directory = temp.path() + QStringLiteral("/missing");
    QVERIFY(controller.startRecursive(missing) > 0);
    QCOMPARE(recursiveFailed.count(), 1);

    RecursiveQuery recursive;
    recursive.directory = root;
    recursive.namePattern = QStringLiteral("*.txt");
    QVERIFY(controller.startRecursive(recursive) > 0);
    QVERIFY(QTest::qWaitFor([&recursiveDone]() { return recursiveDone.count() > 0; }, 5000));
    QCOMPARE(recursiveDone.last().at(1).toInt(), 2);
    QVERIFY(!controller.isRecursiveRunning());

    DuplicateQuery duplicate;
    duplicate.roots = QStringList{root};
    QVERIFY(controller.startDuplicate(duplicate) > 0);
    QVERIFY(QTest::qWaitFor([&duplicateDone]() { return duplicateDone.count() > 0; }, 5000));
    const QVector<DuplicateGroup> groups =
        duplicateDone.last().at(1).value<QVector<DuplicateGroup>>();
    QCOMPARE(groups.size(), 1);
    QCOMPARE(groups.first().files.size(), 2);
    QVERIFY(!controller.isDuplicateRunning());
}

QTEST_GUILESS_MAIN(TestFind)
#include "test_find.moc"
