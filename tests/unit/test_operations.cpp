#include "commands/FileActions.h"
#include "domain/FileOperation.h"
#include "domain/Selection.h"
#include "services/operations/FileOps.h"
#include "services/operations/OperationEngine.h"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QSignalSpy>
#include <QtTest>

using namespace miaolan;
using namespace miaolan::domain;
using namespace miaolan::services;

namespace {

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

bool waitConflict(QSignalSpy &conflicts, quint64 *taskId, QString *source, QString *target)
{
    const bool ready = QTest::qWaitFor([&conflicts]() { return conflicts.count() > 0; }, 15000);
    if (!ready) {
        return false;
    }
    const QList<QVariant> args = conflicts.takeFirst();
    *taskId = args.at(0).toULongLong();
    *source = args.at(1).toString();
    *target = args.at(2).toString();
    return true;
}

bool hasPartialFiles(const QString &directory)
{
    QDirIterator iterator(directory, QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden
                                       | QDir::System,
                          QDirIterator::Subdirectories);
    while (iterator.hasNext()) {
        if (iterator.next().contains(QStringLiteral("miaolan-part"))) {
            return true;
        }
    }
    return false;
}

} // namespace

class TestOperations : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanupTestCase();

    void copyFileAndDirectory();
    void copyConflictBranches();
    void conflictApplyToAll();
    void cancelLeavesNoPartial();
    void moveAndUndo();
    void renameCreateAndUndo();
    void trashAndRestoreUndo();
    void selectionHelpers();
    void taskQueueSnapshot();

private:
    QString rootPath(const QString &name) const { return m_root + QLatin1Char('/') + name; }
    void writeFile(const QString &filePath, const QByteArray &content);
    QByteArray readFile(const QString &filePath) const;

    QString m_root;
};

void TestOperations::initTestCase()
{
    m_root = QDir::tempPath() + QStringLiteral("/miaolan_ops_test_")
             + QString::number(QCoreApplication::applicationPid());
    QDir(m_root).removeRecursively();
    QVERIFY(QDir().mkpath(m_root));
    qputenv("XDG_DATA_HOME", (m_root + QStringLiteral("/xdg")).toLocal8Bit());
}

void TestOperations::init()
{
    QDir(m_root).removeRecursively();
    QVERIFY(QDir().mkpath(m_root));
}

void TestOperations::cleanupTestCase()
{
    QDir(m_root).removeRecursively();
}

void TestOperations::writeFile(const QString &filePath, const QByteArray &content)
{
    QFile file(filePath);
    QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
    file.write(content);
    file.close();
}

QByteArray TestOperations::readFile(const QString &filePath) const
{
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) {
        return QByteArray();
    }
    return file.readAll();
}

void TestOperations::copyFileAndDirectory()
{
    OperationEngine engine;
    QSignalSpy finished(&engine, &OperationEngine::taskFinished);
    writeFile(rootPath(QStringLiteral("src.txt")), QByteArray(200000, 'x'));
    QVERIFY(QDir().mkpath(rootPath(QStringLiteral("srcdir/sub"))));
    writeFile(rootPath(QStringLiteral("srcdir/a.txt")), QByteArray("A"));
    writeFile(rootPath(QStringLiteral("srcdir/sub/b.bin")), QByteArray(512 * 1024, 'z'));
    QVERIFY(QDir().mkpath(rootPath(QStringLiteral("dest"))));

    const quint64 taskId =
        engine.copy({rootPath(QStringLiteral("src.txt")), rootPath(QStringLiteral("srcdir"))},
                    rootPath(QStringLiteral("dest")));
    QVariantList outcome;
    QVERIFY(waitForTask(finished, taskId, &outcome));
    QVERIFY2(outcome.at(1).toBool(), qPrintable(outcome.at(3).toString()));
    QCOMPARE(readFile(rootPath(QStringLiteral("dest/src.txt"))), QByteArray(200000, 'x'));
    QCOMPARE(readFile(rootPath(QStringLiteral("dest/srcdir/sub/b.bin"))),
             QByteArray(512 * 1024, 'z'));
    QVERIFY(!hasPartialFiles(rootPath(QStringLiteral("dest"))));
    QVERIFY(engine.canUndo());
}

void TestOperations::copyConflictBranches()
{
    for (int mode = 0; mode < 3; ++mode) {
        QDir(m_root).removeRecursively();
        QVERIFY(QDir().mkpath(rootPath(QStringLiteral("dest"))));
        writeFile(rootPath(QStringLiteral("a.txt")), QByteArray("NEW"));
        writeFile(rootPath(QStringLiteral("dest/a.txt")), QByteArray("OLD"));

        OperationEngine engine;
        QSignalSpy conflicts(&engine, &OperationEngine::conflictDetected);
        QSignalSpy finished(&engine, &OperationEngine::taskFinished);
        const quint64 taskId = engine.copy({rootPath(QStringLiteral("a.txt"))},
                                           rootPath(QStringLiteral("dest")));
        quint64 conflictTask = 0;
        QString source;
        QString target;
        QVERIFY(waitConflict(conflicts, &conflictTask, &source, &target));
        QCOMPARE(conflictTask, taskId);
        QVERIFY(target.endsWith(QStringLiteral("dest/a.txt")));
        const ConflictChoice choice = mode == 0   ? ConflictChoice::Skip
                                      : mode == 1 ? ConflictChoice::Overwrite
                                                  : ConflictChoice::RenameNew;
        engine.resolveConflict(conflictTask, choice, false);
        QVariantList outcome;
        QVERIFY(waitForTask(finished, taskId, &outcome));
        QVERIFY2(outcome.at(1).toBool(), qPrintable(outcome.at(3).toString()));
        if (mode == 0) {
            QCOMPARE(readFile(rootPath(QStringLiteral("dest/a.txt"))), QByteArray("OLD"));
        } else if (mode == 1) {
            QCOMPARE(readFile(rootPath(QStringLiteral("dest/a.txt"))), QByteArray("NEW"));
        } else {
            QCOMPARE(readFile(rootPath(QStringLiteral("dest/a.txt"))), QByteArray("OLD"));
            QCOMPARE(readFile(rootPath(QStringLiteral("dest/a (1).txt"))), QByteArray("NEW"));
        }
    }
}

void TestOperations::conflictApplyToAll()
{
    QVERIFY(QDir().mkpath(rootPath(QStringLiteral("dest"))));
    writeFile(rootPath(QStringLiteral("a.txt")), QByteArray("NEW-A"));
    writeFile(rootPath(QStringLiteral("b.txt")), QByteArray("NEW-B"));
    writeFile(rootPath(QStringLiteral("dest/a.txt")), QByteArray("OLD-A"));
    writeFile(rootPath(QStringLiteral("dest/b.txt")), QByteArray("OLD-B"));

    OperationEngine engine;
    QSignalSpy conflicts(&engine, &OperationEngine::conflictDetected);
    QSignalSpy finished(&engine, &OperationEngine::taskFinished);
    const quint64 taskId =
        engine.copy({rootPath(QStringLiteral("a.txt")), rootPath(QStringLiteral("b.txt"))},
                    rootPath(QStringLiteral("dest")));
    quint64 conflictTask = 0;
    QString source;
    QString target;
    QVERIFY(waitConflict(conflicts, &conflictTask, &source, &target));
    engine.resolveConflict(conflictTask, ConflictChoice::Overwrite, true);
    QVariantList outcome;
    QVERIFY(waitForTask(finished, taskId, &outcome));
    QVERIFY2(outcome.at(1).toBool(), qPrintable(outcome.at(3).toString()));
    QCOMPARE(conflicts.count(), 0);
    QCOMPARE(readFile(rootPath(QStringLiteral("dest/a.txt"))), QByteArray("NEW-A"));
    QCOMPARE(readFile(rootPath(QStringLiteral("dest/b.txt"))), QByteArray("NEW-B"));
}

void TestOperations::cancelLeavesNoPartial()
{
    QVERIFY(QDir().mkpath(rootPath(QStringLiteral("dest"))));
    QFile big(rootPath(QStringLiteral("big.bin")));
    QVERIFY(big.open(QIODevice::WriteOnly));
    const QByteArray chunk(1024 * 1024, 'q');
    for (int index = 0; index < 64; ++index) {
        big.write(chunk);
    }
    big.close();

    OperationEngine engine;
    QSignalSpy progress(&engine, &OperationEngine::progressChanged);
    QSignalSpy finished(&engine, &OperationEngine::taskFinished);
    const quint64 taskId = engine.copy({rootPath(QStringLiteral("big.bin"))},
                                       rootPath(QStringLiteral("dest")));
    engine.pause(taskId);
    QTest::qWait(80);
    QVERIFY(progress.count() > 0);
    engine.cancel(taskId);
    QVariantList outcome;
    QVERIFY(waitForTask(finished, taskId, &outcome));
    QVERIFY(outcome.at(2).toBool()); // cancelled
    QVERIFY(!fileops::pathExists(rootPath(QStringLiteral("dest/big.bin"))));
    QVERIFY(!hasPartialFiles(rootPath(QStringLiteral("dest"))));
}

void TestOperations::moveAndUndo()
{
    writeFile(rootPath(QStringLiteral("move.txt")), QByteArray("MOVE"));
    QVERIFY(QDir().mkpath(rootPath(QStringLiteral("dest"))));
    OperationEngine engine;
    QSignalSpy finished(&engine, &OperationEngine::taskFinished);
    const quint64 taskId = engine.move({rootPath(QStringLiteral("move.txt"))},
                                       rootPath(QStringLiteral("dest")));
    QVariantList outcome;
    QVERIFY(waitForTask(finished, taskId, &outcome));
    QVERIFY2(outcome.at(1).toBool(), qPrintable(outcome.at(3).toString()));
    QVERIFY(!fileops::pathExists(rootPath(QStringLiteral("move.txt"))));
    QCOMPARE(readFile(rootPath(QStringLiteral("dest/move.txt"))), QByteArray("MOVE"));

    QVERIFY(engine.canUndo());
    const quint64 undoId = engine.undo();
    QVERIFY(undoId != 0);
    QVERIFY(waitForTask(finished, undoId, &outcome));
    QVERIFY2(outcome.at(1).toBool(), qPrintable(outcome.at(3).toString()));
    QCOMPARE(readFile(rootPath(QStringLiteral("move.txt"))), QByteArray("MOVE"));
    QVERIFY(!fileops::pathExists(rootPath(QStringLiteral("dest/move.txt"))));
}

void TestOperations::renameCreateAndUndo()
{
    writeFile(rootPath(QStringLiteral("old.txt")), QByteArray("R"));
    OperationEngine engine;
    QSignalSpy finished(&engine, &OperationEngine::taskFinished);
    QVariantList outcome;

    quint64 taskId = engine.renameEntry(rootPath(QStringLiteral("old.txt")),
                                        QStringLiteral("new.txt"));
    QVERIFY(waitForTask(finished, taskId, &outcome));
    QVERIFY2(outcome.at(1).toBool(), qPrintable(outcome.at(3).toString()));
    QVERIFY(fileops::pathExists(rootPath(QStringLiteral("new.txt"))));
    QVERIFY(!fileops::pathExists(rootPath(QStringLiteral("old.txt"))));
    taskId = engine.undo();
    QVERIFY(waitForTask(finished, taskId, &outcome));
    QVERIFY(fileops::pathExists(rootPath(QStringLiteral("old.txt"))));

    taskId = engine.createFolder(m_root, QStringLiteral("created_dir"));
    QVERIFY(waitForTask(finished, taskId, &outcome));
    QVERIFY2(outcome.at(1).toBool(), qPrintable(outcome.at(3).toString()));
    QVERIFY(QDir(rootPath(QStringLiteral("created_dir"))).exists());
    taskId = engine.undo();
    QVERIFY(waitForTask(finished, taskId, &outcome));
    QVERIFY(!fileops::pathExists(rootPath(QStringLiteral("created_dir"))));

    taskId = engine.createFile(m_root, QStringLiteral("created.txt"));
    QVERIFY(waitForTask(finished, taskId, &outcome));
    QVERIFY2(outcome.at(1).toBool(), qPrintable(outcome.at(3).toString()));
    QVERIFY(fileops::pathExists(rootPath(QStringLiteral("created.txt"))));
    taskId = engine.undo();
    QVERIFY(waitForTask(finished, taskId, &outcome));
    QVERIFY(!fileops::pathExists(rootPath(QStringLiteral("created.txt"))));
}

void TestOperations::trashAndRestoreUndo()
{
    writeFile(rootPath(QStringLiteral("gone.txt")), QByteArray("BYE"));
    OperationEngine engine;
    QSignalSpy finished(&engine, &OperationEngine::taskFinished);
    const quint64 taskId = engine.trash({rootPath(QStringLiteral("gone.txt"))});
    QVariantList outcome;
    QVERIFY(waitForTask(finished, taskId, &outcome));
    QVERIFY2(outcome.at(1).toBool(), qPrintable(outcome.at(3).toString()));
    QVERIFY(!fileops::pathExists(rootPath(QStringLiteral("gone.txt"))));
    QVERIFY(QDir(rootPath(QStringLiteral("xdg/Trash/files"))).exists());

    QVERIFY(engine.canUndo());
    const quint64 undoId = engine.undo();
    QVERIFY(waitForTask(finished, undoId, &outcome));
    QVERIFY2(outcome.at(1).toBool(), qPrintable(outcome.at(3).toString()));
    QCOMPARE(readFile(rootPath(QStringLiteral("gone.txt"))), QByteArray("BYE"));
}

void TestOperations::selectionHelpers()
{
    const QStringList existing{QStringLiteral("b"), QStringLiteral("c"), QStringLiteral("d")};
    const QStringList selected{QStringLiteral("a"), QStringLiteral("b"), QStringLiteral("c")};
    QCOMPARE(intersectExisting(selected, existing),
             (QStringList{QStringLiteral("b"), QStringLiteral("c")}));
    QCOMPARE(invertSelection({QStringLiteral("a"), QStringLiteral("b"), QStringLiteral("c")},
                             {QStringLiteral("b")}),
             (QStringList{QStringLiteral("a"), QStringLiteral("c")}));
}

void TestOperations::taskQueueSnapshot()
{
    QVERIFY(QDir().mkpath(rootPath(QStringLiteral("dest"))));
    writeFile(rootPath(QStringLiteral("a.txt")), QByteArray("NEW"));
    writeFile(rootPath(QStringLiteral("dest/a.txt")), QByteArray("OLD"));

    OperationEngine engine;
    commands::FileActions actions(&engine, nullptr);
    QSignalSpy queueSpy(&actions, &commands::FileActions::queueChanged);
    QSignalSpy conflicts(&engine, &OperationEngine::conflictDetected);
    QSignalSpy finished(&engine, &OperationEngine::taskFinished);
    QVERIFY(actions.taskQueue().isEmpty());
    QVERIFY(engine.tasks().isEmpty());

    // 首项任务因目标冲突阻塞在工作线程，便于稳定观察「运行中 + 等待中」的队列快照。
    QVERIFY(actions.dropPaths(QStringList{rootPath(QStringLiteral("a.txt"))},
                              rootPath(QStringLiteral("dest")), true));
    quint64 activeId = 0;
    QString source;
    QString target;
    QVERIFY(waitConflict(conflicts, &activeId, &source, &target));
    QVERIFY(activeId != 0);

    actions.createFolder(rootPath(QStringLiteral("dest")), QStringLiteral("sub"));
    actions.renamePath(rootPath(QStringLiteral("dest/a.txt")), QStringLiteral("b.txt"));

    QList<domain::OperationTaskInfo> snapshot = actions.taskQueue();
    QCOMPARE(snapshot.size(), 3);
    QCOMPARE(snapshot.at(0).id, activeId);
    QVERIFY(snapshot.at(0).active);
    QVERIFY(!snapshot.at(0).paused);
    QVERIFY2(snapshot.at(0).description.startsWith(QStringLiteral("正在复制")),
             qPrintable(snapshot.at(0).description));
    QVERIFY(!snapshot.at(1).active);
    QVERIFY2(snapshot.at(1).description.startsWith(QStringLiteral("新建文件夹")),
             qPrintable(snapshot.at(1).description));
    QVERIFY(snapshot.at(1).description.contains(QStringLiteral("sub")));
    QVERIFY(!snapshot.at(2).active);
    QVERIFY(snapshot.at(2).description.contains(QStringLiteral("b.txt")));
    QVERIFY(queueSpy.count() > 0);

    const quint64 folderId = snapshot.at(1).id;
    const quint64 renameId = snapshot.at(2).id;

    // 暂停/继续运行中任务反映到快照。
    engine.pause(activeId);
    QVERIFY(actions.taskQueue().at(0).paused);
    engine.resume(activeId);
    QVERIFY(!actions.taskQueue().at(0).paused);

    // 取消排队中的任务：立即移出队列并通知取消结果，其余任务不受影响。
    engine.cancel(folderId);
    snapshot = actions.taskQueue();
    QCOMPARE(snapshot.size(), 2);
    QCOMPARE(snapshot.at(1).id, renameId);
    QVariantList outcome;
    QVERIFY(waitForTask(finished, folderId, &outcome));
    QVERIFY(outcome.at(2).toBool());

    // 放行首项任务后，队列继续推进直至清空。
    engine.resolveConflict(activeId, ConflictChoice::Skip, false);
    QVERIFY(waitForTask(finished, activeId, &outcome));
    QVERIFY2(outcome.at(1).toBool(), qPrintable(outcome.at(3).toString()));
    QVERIFY(waitForTask(finished, renameId, &outcome));
    QVERIFY2(outcome.at(1).toBool(), qPrintable(outcome.at(3).toString()));
    QVERIFY(actions.taskQueue().isEmpty());
    QVERIFY(engine.tasks().isEmpty());
    QVERIFY(QFile::exists(rootPath(QStringLiteral("dest/b.txt"))));
    QVERIFY(!QFile::exists(rootPath(QStringLiteral("dest/sub"))));
}

QTEST_GUILESS_MAIN(TestOperations)
#include "test_operations.moc"
