#include "domain/Rename.h"
#include "services/operations/FileOps.h"
#include "services/operations/OperationEngine.h"
#include "services/rename/RenamePlan.h"
#include "services/rename/RenameTemplate.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QSignalSpy>
#include <QtTest>

using namespace miaolan;
using namespace miaolan::domain;
using namespace miaolan::services;

namespace {

QStringList namesOf(const RenamePlan &plan)
{
    QStringList result;
    for (const RenameItem &item : plan.items) {
        result.append(item.newName);
    }
    return result;
}

bool waitForTask(QSignalSpy &finished, quint64 taskId, QVariantList *outcome)
{
    const bool ready = QTest::qWaitFor(
        [&finished, taskId]() {
            for (int index = 0; index < finished.count(); ++index) {
                if (finished.at(index).at(0).toULongLong() == taskId) {
                    return true;
                }
            }
            return false;
        },
        15000);
    if (!ready) {
        return false;
    }
    for (int index = 0; index < finished.count(); ++index) {
        if (finished.at(index).at(0).toULongLong() == taskId) {
            *outcome = finished.takeAt(index);
            return true;
        }
    }
    return false;
}

void writeFile(const QString &filePath, const QByteArray &content)
{
    QFile file(filePath);
    if (file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        file.write(content);
        file.close();
    }
}

} // namespace

class TestRename : public QObject
{
    Q_OBJECT

private slots:
    void templateExpansion();
    void planRegexAndCounter();
    void planConflictAndInvalidNames();
    void planUnchangedAndRegexError();
    void engineBatchRenameAndUndo();
    void engineCyclicSwapAndUndo();
    void engineConflictAborts();
};

void TestRename::templateExpansion()
{
    QCOMPARE(expandRenameTemplate(QStringLiteral("{name}{ext}"), QStringLiteral("a"), QStringLiteral(".txt"),
                                  1, QStringLiteral("20261216")),
             QStringLiteral("a.txt"));
    QCOMPARE(expandRenameTemplate(QStringLiteral("{name}_{n:3}{ext}"), QStringLiteral("img"),
                                  QStringLiteral(".jpg"), 7, QStringLiteral("20261216")),
             QStringLiteral("img_007.jpg"));
    QCOMPARE(expandRenameTemplate(QStringLiteral("{date}-{n}-{{x}}"), QStringLiteral("a"),
                                  QString(), 2, QStringLiteral("20261216")),
             QStringLiteral("20261216-2-{x}"));
    QCOMPARE(expandRenameTemplate(QStringLiteral("{unknown}{name}"), QStringLiteral("a"), QString(),
                                  2, QStringLiteral("20261216")),
             QStringLiteral("{unknown}a"));
    QString base;
    QString ext;
    splitFileName(QStringLiteral("archive.tar.gz"), &base, &ext);
    QCOMPARE(base, QStringLiteral("archive.tar"));
    QCOMPARE(ext, QStringLiteral(".gz"));
    splitFileName(QStringLiteral(".bashrc"), &base, &ext);
    QCOMPARE(base, QStringLiteral(".bashrc"));
    QVERIFY(ext.isEmpty());
}

void TestRename::planRegexAndCounter()
{
    RenameRule rule;
    rule.nameTemplate = QStringLiteral("{name}_{n:2}{ext}");
    rule.useRegex = true;
    rule.regexPattern = QStringLiteral("IMG_(\\d+)");
    rule.regexReplacement = QStringLiteral("photo_\\1");
    rule.startNumber = 5;
    rule.step = 2;
    const RenamePlan plan = buildRenamePlan({QStringLiteral("IMG_001.jpg"), QStringLiteral("IMG_002.png")},
                                            {QStringLiteral("IMG_001.jpg"), QStringLiteral("IMG_002.png")},
                                            rule, QStringLiteral("20261216"));
    QVERIFY2(plan.executable(), qPrintable(plan.ruleError));
    QCOMPARE(namesOf(plan),
             (QStringList{QStringLiteral("photo_001_05.jpg"), QStringLiteral("photo_002_07.png")}));
    QCOMPARE(plan.changedCount(), 2);
}

void TestRename::planConflictAndInvalidNames()
{
    RenameRule fixed;
    fixed.nameTemplate = QStringLiteral("same.txt");
    RenamePlan plan = buildRenamePlan(
        {QStringLiteral("a.txt"), QStringLiteral("b.txt")},
        {QStringLiteral("a.txt"), QStringLiteral("b.txt")}, fixed, QStringLiteral("20261216"));
    QVERIFY(plan.hasErrors());
    QVERIFY(!plan.executable());
    QVERIFY(!plan.items.at(0).error.isEmpty());
    QVERIFY(!plan.items.at(1).error.isEmpty());

    RenameRule existing;
    existing.nameTemplate = QStringLiteral("taken.txt");
    plan = buildRenamePlan({QStringLiteral("a.txt")},
                           {QStringLiteral("a.txt"), QStringLiteral("taken.txt")}, existing,
                           QStringLiteral("20261216"));
    QVERIFY(plan.items.at(0).error.contains(QStringLiteral("已存在")));

    RenameRule invalid;
    invalid.useRegex = true;
    invalid.regexPattern = QStringLiteral(".*");
    invalid.regexReplacement = QStringLiteral("bad/name");
    plan = buildRenamePlan({QStringLiteral("a.txt")}, {QStringLiteral("a.txt")}, invalid,
                           QStringLiteral("20261216"));
    QVERIFY(!plan.items.at(0).error.isEmpty());
    QVERIFY(!plan.executable());

    RenameRule emptyResult;
    emptyResult.useRegex = true;
    emptyResult.regexPattern = QStringLiteral(".*");
    emptyResult.regexReplacement = QString();
    plan = buildRenamePlan({QStringLiteral("a.txt")}, {QStringLiteral("a.txt")}, emptyResult,
                           QStringLiteral("20261216"));
    QVERIFY(!plan.items.at(0).error.isEmpty());
}

void TestRename::planUnchangedAndRegexError()
{
    RenameRule unchanged;
    unchanged.nameTemplate = QStringLiteral("{name}{ext}");
    RenamePlan plan = buildRenamePlan({QStringLiteral("a.txt")}, {QStringLiteral("a.txt")}, unchanged,
                                      QStringLiteral("20261216"));
    QVERIFY(!plan.hasErrors());
    QCOMPARE(plan.changedCount(), 0);
    QVERIFY(!plan.executable());

    RenameRule badRegex;
    badRegex.useRegex = true;
    badRegex.regexPattern = QStringLiteral("(");
    plan = buildRenamePlan({QStringLiteral("a.txt")}, {QStringLiteral("a.txt")}, badRegex,
                           QStringLiteral("20261216"));
    QVERIFY(!plan.ruleError.isEmpty());
    QVERIFY(!plan.executable());
}

void TestRename::engineBatchRenameAndUndo()
{
    const QString root = QDir::tempPath() + QStringLiteral("/miaolan_rename_test_")
                         + QString::number(QCoreApplication::applicationPid());
    QDir(root).removeRecursively();
    QVERIFY(QDir().mkpath(root));
    writeFile(root + QStringLiteral("/one.txt"), QByteArray("ONE"));
    writeFile(root + QStringLiteral("/two.txt"), QByteArray("TWO"));

    OperationEngine engine;
    QSignalSpy finished(&engine, &OperationEngine::taskFinished);
    const quint64 taskId = engine.batchRename(
        {root + QStringLiteral("/one.txt"), root + QStringLiteral("/two.txt")},
        {QStringLiteral("01.txt"), QStringLiteral("02.txt")});
    QVERIFY(taskId != 0);
    QVariantList outcome;
    QVERIFY(waitForTask(finished, taskId, &outcome));
    QVERIFY2(outcome.at(1).toBool(), qPrintable(outcome.at(3).toString()));
    QVERIFY(fileops::pathExists(root + QStringLiteral("/01.txt")));
    QVERIFY(fileops::pathExists(root + QStringLiteral("/02.txt")));
    QVERIFY(!fileops::pathExists(root + QStringLiteral("/one.txt")));

    QVERIFY(engine.canUndo());
    const quint64 undoId = engine.undo();
    QVERIFY(waitForTask(finished, undoId, &outcome));
    QVERIFY2(outcome.at(1).toBool(), qPrintable(outcome.at(3).toString()));
    QVERIFY(fileops::pathExists(root + QStringLiteral("/one.txt")));
    QVERIFY(fileops::pathExists(root + QStringLiteral("/two.txt")));
    QVERIFY(!fileops::pathExists(root + QStringLiteral("/01.txt")));
    QDir(root).removeRecursively();
}

void TestRename::engineCyclicSwapAndUndo()
{
    const QString root = QDir::tempPath() + QStringLiteral("/miaolan_rename_swap_")
                         + QString::number(QCoreApplication::applicationPid());
    QDir(root).removeRecursively();
    QVERIFY(QDir().mkpath(root));
    writeFile(root + QStringLiteral("/a.txt"), QByteArray("A"));
    writeFile(root + QStringLiteral("/b.txt"), QByteArray("B"));

    OperationEngine engine;
    QSignalSpy finished(&engine, &OperationEngine::taskFinished);
    const quint64 taskId = engine.batchRename(
        {root + QStringLiteral("/a.txt"), root + QStringLiteral("/b.txt")},
        {QStringLiteral("b.txt"), QStringLiteral("a.txt")});
    QVariantList outcome;
    QVERIFY(waitForTask(finished, taskId, &outcome));
    QVERIFY2(outcome.at(1).toBool(), qPrintable(outcome.at(3).toString()));
    QFile swappedA(root + QStringLiteral("/a.txt"));
    QVERIFY(swappedA.open(QIODevice::ReadOnly));
    QCOMPARE(swappedA.readAll(), QByteArray("B"));
    swappedA.close();
    QFile swappedB(root + QStringLiteral("/b.txt"));
    QVERIFY(swappedB.open(QIODevice::ReadOnly));
    QCOMPARE(swappedB.readAll(), QByteArray("A"));
    swappedB.close();

    const quint64 undoId = engine.undo();
    QVERIFY(waitForTask(finished, undoId, &outcome));
    QVERIFY2(outcome.at(1).toBool(), qPrintable(outcome.at(3).toString()));
    QFile restoredA(root + QStringLiteral("/a.txt"));
    QVERIFY(restoredA.open(QIODevice::ReadOnly));
    QCOMPARE(restoredA.readAll(), QByteArray("A"));
    QDir(root).removeRecursively();
}

void TestRename::engineConflictAborts()
{
    const QString root = QDir::tempPath() + QStringLiteral("/miaolan_rename_conflict_")
                         + QString::number(QCoreApplication::applicationPid());
    QDir(root).removeRecursively();
    QVERIFY(QDir().mkpath(root));
    writeFile(root + QStringLiteral("/a.txt"), QByteArray("A"));
    writeFile(root + QStringLiteral("/taken.txt"), QByteArray("T"));

    OperationEngine engine;
    QSignalSpy finished(&engine, &OperationEngine::taskFinished);
    const quint64 taskId = engine.batchRename({root + QStringLiteral("/a.txt")},
                                              {QStringLiteral("taken.txt")});
    QVariantList outcome;
    QVERIFY(waitForTask(finished, taskId, &outcome));
    QVERIFY(!outcome.at(1).toBool());
    QVERIFY(fileops::pathExists(root + QStringLiteral("/a.txt")));
    QFile taken(root + QStringLiteral("/taken.txt"));
    QVERIFY(taken.open(QIODevice::ReadOnly));
    QCOMPARE(taken.readAll(), QByteArray("T"));
    QDir(root).removeRecursively();
}

QTEST_GUILESS_MAIN(TestRename)
#include "test_rename.moc"
