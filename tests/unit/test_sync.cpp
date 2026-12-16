#include "commands/SyncController.h"
#include "domain/SyncModels.h"
#include "domain/SyncPlan.h"
#include "services/operations/OperationEngine.h"
#include "services/sync/DirectoryComparer.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

using namespace miaolan;
using namespace miaolan::commands;
using namespace miaolan::domain;
using namespace miaolan::services;

namespace {

void writeFile(const QString &path, const QByteArray &data, qint64 mtimeSecs = 0)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile file(path);
    if (file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        file.write(data);
        file.close();
    }
    if (mtimeSecs > 0) {
        QFile touched(path);
        if (touched.open(QIODevice::ReadOnly)) {
            touched.setFileTime(QDateTime::fromSecsSinceEpoch(mtimeSecs),
                                QFileDevice::FileModificationTime);
            touched.close();
        }
    }
}

QByteArray readFile(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return QByteArray();
    }
    return file.readAll();
}

const SyncEntry *findEntry(const QList<SyncEntry> &entries, const QString &relative)
{
    for (const SyncEntry &entry : entries) {
        if (entry.relativePath == relative) {
            return &entry;
        }
    }
    return nullptr;
}

bool waitTaskCount(QSignalSpy &finished, int expected, int timeoutMs = 15000)
{
    return QTest::qWaitFor([&finished, expected]() { return finished.count() >= expected; },
                           timeoutMs);
}

void buildSampleDirs(const QString &left, const QString &right)
{
    writeFile(left + QStringLiteral("/common.txt"), "same", 1000);
    writeFile(right + QStringLiteral("/common.txt"), "same", 1000);
    writeFile(left + QStringLiteral("/diff.txt"), "abc", 2000);
    writeFile(right + QStringLiteral("/diff.txt"), "abcd", 1000);
    writeFile(left + QStringLiteral("/leftOnly.txt"), "L", 1500);
    writeFile(right + QStringLiteral("/rightOnly.txt"), "R", 1500);
    writeFile(left + QStringLiteral("/bothDir/shared.txt"), "s", 1000);
    writeFile(right + QStringLiteral("/bothDir/shared.txt"), "s", 1000);
    writeFile(left + QStringLiteral("/onlyLeftDir/child.txt"), "c", 1000);
    writeFile(right + QStringLiteral("/onlyRightDir/child.txt"), "c", 1000);
    writeFile(left + QStringLiteral("/typeclash/inside.txt"), "i", 1000);
    writeFile(right + QStringLiteral("/typeclash"), "x", 1000);
    writeFile(left + QStringLiteral("/.hidden.txt"), "h", 1000);
}

} // namespace

class TestSync : public QObject
{
    Q_OBJECT

private slots:
    void modelsValidation();
    void comparer();
    void comparerOptions();
    void planJson();
    void controllerActions();
    void executeCopiesSelected();
    void planExportImport();
    void planErrors();
};

void TestSync::modelsValidation()
{
    QCOMPARE(syncDiffTitle(SyncDiff::Same), QStringLiteral("相同"));
    QCOMPARE(syncDiffTitle(SyncDiff::LeftOnly), QStringLiteral("仅左侧"));
    QCOMPARE(syncDiffTitle(SyncDiff::RightOnly), QStringLiteral("仅右侧"));
    QCOMPARE(syncDiffTitle(SyncDiff::Different), QStringLiteral("不同"));
    QCOMPARE(syncActionTitle(SyncAction::None), QStringLiteral("不处理"));
    QCOMPARE(syncActionTitle(SyncAction::CopyToRight), QStringLiteral("左 → 右"));
    QCOMPARE(syncActionTitle(SyncAction::CopyToLeft), QStringLiteral("右 → 左"));

    SyncDiff diff = SyncDiff::Same;
    QVERIFY(syncDiffFromKey(QString::fromLatin1(syncDiffKey(SyncDiff::Different)), &diff));
    QCOMPARE(static_cast<int>(diff), static_cast<int>(SyncDiff::Different));
    QVERIFY(!syncDiffFromKey(QStringLiteral("bogus"), &diff));
    SyncAction action = SyncAction::None;
    QVERIFY(syncActionFromKey(QString::fromLatin1(syncActionKey(SyncAction::CopyToLeft)), &action));
    QCOMPARE(static_cast<int>(action), static_cast<int>(SyncAction::CopyToLeft));
    QVERIFY(!syncActionFromKey(QStringLiteral("bogus"), &action));

    QVERIFY(isSafeSyncRelativePath(QStringLiteral("a")));
    QVERIFY(isSafeSyncRelativePath(QStringLiteral("dir/sub/file.txt")));
    QVERIFY(!isSafeSyncRelativePath(QString()));
    QVERIFY(!isSafeSyncRelativePath(QStringLiteral("/abs")));
    QVERIFY(!isSafeSyncRelativePath(QStringLiteral("trail/")));
    QVERIFY(!isSafeSyncRelativePath(QStringLiteral("a//b")));
    QVERIFY(!isSafeSyncRelativePath(QStringLiteral(".")));
    QVERIFY(!isSafeSyncRelativePath(QStringLiteral("a/../b")));
    QVERIFY(!isSafeSyncRelativePath(QStringLiteral("../a")));
    QVERIFY(!isSafeSyncRelativePath(QStringLiteral("a/./b")));

    SyncEntry entry;
    entry.relativePath = QStringLiteral("a.txt");
    entry.diff = SyncDiff::Same;
    QVERIFY(isSyncActionAllowed(entry, SyncAction::None));
    QVERIFY(!isSyncActionAllowed(entry, SyncAction::CopyToRight));
    QVERIFY(!isSyncActionAllowed(entry, SyncAction::CopyToLeft));
    QCOMPARE(static_cast<int>(defaultSyncAction(entry)), static_cast<int>(SyncAction::None));

    entry.diff = SyncDiff::LeftOnly;
    entry.leftExists = true;
    QVERIFY(isSyncActionAllowed(entry, SyncAction::CopyToRight));
    QVERIFY(!isSyncActionAllowed(entry, SyncAction::CopyToLeft));
    QCOMPARE(static_cast<int>(defaultSyncAction(entry)), static_cast<int>(SyncAction::CopyToRight));

    entry.diff = SyncDiff::RightOnly;
    entry.leftExists = false;
    entry.rightExists = true;
    QVERIFY(isSyncActionAllowed(entry, SyncAction::CopyToLeft));
    QVERIFY(!isSyncActionAllowed(entry, SyncAction::CopyToRight));
    QCOMPARE(static_cast<int>(defaultSyncAction(entry)), static_cast<int>(SyncAction::CopyToLeft));

    entry.diff = SyncDiff::Different;
    entry.leftExists = true;
    entry.leftIsDir = false;
    entry.rightIsDir = false;
    entry.leftModifiedSecs = 200;
    entry.rightModifiedSecs = 100;
    QVERIFY(isSyncActionAllowed(entry, SyncAction::CopyToRight));
    QVERIFY(isSyncActionAllowed(entry, SyncAction::CopyToLeft));
    QCOMPARE(static_cast<int>(defaultSyncAction(entry)), static_cast<int>(SyncAction::CopyToRight));
    entry.leftModifiedSecs = 100;
    entry.rightModifiedSecs = 200;
    QCOMPARE(static_cast<int>(defaultSyncAction(entry)), static_cast<int>(SyncAction::CopyToLeft));
    entry.leftModifiedSecs = 100;
    entry.rightModifiedSecs = 100;
    QCOMPARE(static_cast<int>(defaultSyncAction(entry)), static_cast<int>(SyncAction::None));

    // 类型冲突（目录 vs 文件）不自动覆盖。
    entry.leftIsDir = true;
    entry.rightIsDir = false;
    entry.leftModifiedSecs = 500;
    entry.rightModifiedSecs = 100;
    QCOMPARE(static_cast<int>(defaultSyncAction(entry)), static_cast<int>(SyncAction::None));
    QVERIFY(isSyncActionAllowed(entry, SyncAction::CopyToRight));

    QList<SyncEntry> list;
    entry.diff = SyncDiff::LeftOnly;
    entry.action = SyncAction::None;
    list.append(entry);
    SyncEntry rightOnly;
    rightOnly.diff = SyncDiff::RightOnly;
    list.append(rightOnly);
    applyDefaultSyncActions(list);
    QCOMPARE(static_cast<int>(list.at(0).action), static_cast<int>(SyncAction::CopyToRight));
    QCOMPARE(static_cast<int>(list.at(1).action), static_cast<int>(SyncAction::CopyToLeft));
}

void TestSync::comparer()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    const QString left = temp.path() + QStringLiteral("/L");
    const QString right = temp.path() + QStringLiteral("/R");
    QVERIFY(QDir().mkpath(left));
    QVERIFY(QDir().mkpath(right));
    buildSampleDirs(left, right);

    QList<SyncEntry> entries;
    QString error;
    SyncOptions options;
    QVERIFY2(DirectoryComparer::compare(left, right, options, &entries, &error),
             qPrintable(error));
    QVERIFY(error.isEmpty());
    QCOMPARE(entries.size(), 9);

    const SyncEntry *common = findEntry(entries, QStringLiteral("common.txt"));
    QVERIFY(common);
    QCOMPARE(static_cast<int>(common->diff), static_cast<int>(SyncDiff::Same));
    QCOMPARE(static_cast<int>(common->action), static_cast<int>(SyncAction::None));

    const SyncEntry *diff = findEntry(entries, QStringLiteral("diff.txt"));
    QVERIFY(diff);
    QCOMPARE(static_cast<int>(diff->diff), static_cast<int>(SyncDiff::Different));
    QCOMPARE(diff->leftSize, qint64(3));
    QCOMPARE(diff->rightSize, qint64(4));
    QCOMPARE(diff->leftExists, true);
    QCOMPARE(diff->rightExists, true);

    const SyncEntry *leftOnly = findEntry(entries, QStringLiteral("leftOnly.txt"));
    QVERIFY(leftOnly);
    QCOMPARE(static_cast<int>(leftOnly->diff), static_cast<int>(SyncDiff::LeftOnly));
    QCOMPARE(leftOnly->leftExists, true);
    QCOMPARE(leftOnly->rightExists, false);

    const SyncEntry *rightOnly = findEntry(entries, QStringLiteral("rightOnly.txt"));
    QVERIFY(rightOnly);
    QCOMPARE(static_cast<int>(rightOnly->diff), static_cast<int>(SyncDiff::RightOnly));
    QCOMPARE(rightOnly->leftExists, false);

    const SyncEntry *bothDir = findEntry(entries, QStringLiteral("bothDir"));
    QVERIFY(bothDir);
    QCOMPARE(static_cast<int>(bothDir->diff), static_cast<int>(SyncDiff::Same));
    QVERIFY(bothDir->isDir);
    QVERIFY(findEntry(entries, QStringLiteral("bothDir/shared.txt")));

    const SyncEntry *onlyLeftDir = findEntry(entries, QStringLiteral("onlyLeftDir"));
    QVERIFY(onlyLeftDir);
    QCOMPARE(static_cast<int>(onlyLeftDir->diff), static_cast<int>(SyncDiff::LeftOnly));
    QVERIFY(onlyLeftDir->leftIsDir);
    QCOMPARE(onlyLeftDir->rightExists, false);
    // 一侧独有目录不展开子项，避免重复条目。
    QVERIFY(!findEntry(entries, QStringLiteral("onlyLeftDir/child.txt")));
    QVERIFY(findEntry(entries, QStringLiteral("onlyRightDir")));
    QVERIFY(!findEntry(entries, QStringLiteral("onlyRightDir/child.txt")));

    const SyncEntry *typeclash = findEntry(entries, QStringLiteral("typeclash"));
    QVERIFY(typeclash);
    QCOMPARE(static_cast<int>(typeclash->diff), static_cast<int>(SyncDiff::Different));
    QCOMPARE(typeclash->leftIsDir, true);
    QCOMPARE(typeclash->rightIsDir, false);
    QCOMPARE(static_cast<int>(defaultSyncAction(*typeclash)), static_cast<int>(SyncAction::None));

    QVERIFY(!findEntry(entries, QStringLiteral(".hidden.txt")));

    applyDefaultSyncActions(entries);
    QVERIFY(findEntry(entries, QStringLiteral("leftOnly.txt"))->action == SyncAction::CopyToRight);
    QVERIFY(findEntry(entries, QStringLiteral("rightOnly.txt"))->action == SyncAction::CopyToLeft);
    QVERIFY(findEntry(entries, QStringLiteral("diff.txt"))->action == SyncAction::CopyToRight);
    QVERIFY(findEntry(entries, QStringLiteral("typeclash"))->action == SyncAction::None);

}

void TestSync::comparerOptions()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    const QString left = temp.path() + QStringLiteral("/L");
    const QString right = temp.path() + QStringLiteral("/R");
    QVERIFY(QDir().mkpath(left));
    QVERIFY(QDir().mkpath(right));
    buildSampleDirs(left, right);
    writeFile(left + QStringLiteral("/timeonly.txt"), "abcd", 1000);
    writeFile(right + QStringLiteral("/timeonly.txt"), "abcd", 1004);

    QList<SyncEntry> entries;
    QString error;
    SyncOptions options;
    options.includeHidden = true;
    options.timeToleranceSecs = 10;
    QVERIFY(DirectoryComparer::compare(left, right, options, &entries, &error));
    const SyncEntry *hidden = findEntry(entries, QStringLiteral(".hidden.txt"));
    QVERIFY(hidden);
    QCOMPARE(static_cast<int>(hidden->diff), static_cast<int>(SyncDiff::LeftOnly));
    const SyncEntry *timeOnly = findEntry(entries, QStringLiteral("timeonly.txt"));
    QVERIFY(timeOnly);
    QCOMPARE(static_cast<int>(timeOnly->diff), static_cast<int>(SyncDiff::Same));

    options.timeToleranceSecs = 2;
    QVERIFY(DirectoryComparer::compare(left, right, options, &entries, &error));
    const SyncEntry *tight = findEntry(entries, QStringLiteral("timeonly.txt"));
    QVERIFY(tight);
    QCOMPARE(static_cast<int>(tight->diff), static_cast<int>(SyncDiff::Different));
    QCOMPARE(static_cast<int>(defaultSyncAction(*tight)), static_cast<int>(SyncAction::CopyToLeft));

    options.recursive = false;
    QVERIFY(DirectoryComparer::compare(left, right, options, &entries, &error));
    QVERIFY(!findEntry(entries, QStringLiteral("bothDir/shared.txt")));
    const SyncEntry *flatDir = findEntry(entries, QStringLiteral("bothDir"));
    QVERIFY(flatDir);
    QCOMPARE(static_cast<int>(flatDir->diff), static_cast<int>(SyncDiff::Same));

    error.clear();
    QVERIFY(!DirectoryComparer::compare(left, temp.path() + QStringLiteral("/missing"), options,
                                        &entries, &error));
    QVERIFY(error.contains(QStringLiteral("不存在")));
    QVERIFY(entries.isEmpty());
}

void TestSync::planJson()
{
    SyncPlan plan;
    plan.leftRoot = QStringLiteral("/tmp/left");
    plan.rightRoot = QStringLiteral("/tmp/right");
    plan.options.recursive = false;
    plan.options.includeHidden = true;
    plan.options.timeToleranceSecs = 5;
    plan.actions.insert(QStringLiteral("a.txt"), SyncAction::CopyToRight);
    plan.actions.insert(QStringLiteral("sub/b.txt"), SyncAction::CopyToLeft);
    plan.actions.insert(QStringLiteral("ignored.txt"), SyncAction::None);

    const QJsonObject object = syncPlanToJson(plan);
    QCOMPARE(object.value(QStringLiteral("format")).toString(),
             QStringLiteral("miaolan-sync-plan"));
    QCOMPARE(object.value(QStringLiteral("formatVersion")).toInt(), 1);
    QCOMPARE(object.value(QStringLiteral("actions")).toArray().size(), 2);

    SyncPlan parsed;
    QString error;
    QVERIFY2(syncPlanFromJson(object, &parsed, &error), qPrintable(error));
    QCOMPARE(parsed.leftRoot, plan.leftRoot);
    QCOMPARE(parsed.rightRoot, plan.rightRoot);
    QCOMPARE(parsed.options.recursive, false);
    QCOMPARE(parsed.options.includeHidden, true);
    QCOMPARE(parsed.options.timeToleranceSecs, qint64(5));
    QCOMPARE(parsed.actions.size(), 2);
    QCOMPARE(static_cast<int>(parsed.actions.value(QStringLiteral("a.txt"))), static_cast<int>(SyncAction::CopyToRight));
    QCOMPARE(static_cast<int>(parsed.actions.value(QStringLiteral("sub/b.txt"))), static_cast<int>(SyncAction::CopyToLeft));
    QVERIFY(!parsed.actions.contains(QStringLiteral("ignored.txt")));

    QJsonObject bad = object;
    bad.insert(QStringLiteral("format"), QStringLiteral("other"));
    QVERIFY(!syncPlanFromJson(bad, &parsed, &error));
    QVERIFY(!error.isEmpty());

    bad = object;
    bad.insert(QStringLiteral("formatVersion"), 2);
    QVERIFY(!syncPlanFromJson(bad, &parsed, &error));

    bad = object;
    bad.remove(QStringLiteral("options"));
    QVERIFY(!syncPlanFromJson(bad, &parsed, &error));

    bad = object;
    QJsonArray actions;
    QJsonObject item;
    item.insert(QStringLiteral("path"), QStringLiteral("../escape"));
    item.insert(QStringLiteral("action"), QStringLiteral("copyToRight"));
    actions.append(item);
    bad.insert(QStringLiteral("actions"), actions);
    QVERIFY(!syncPlanFromJson(bad, &parsed, &error));

    bad = object;
    actions = QJsonArray();
    item = QJsonObject();
    item.insert(QStringLiteral("path"), QStringLiteral("a.txt"));
    item.insert(QStringLiteral("action"), QStringLiteral("bogus"));
    actions.append(item);
    bad.insert(QStringLiteral("actions"), actions);
    QVERIFY(!syncPlanFromJson(bad, &parsed, &error));
}

void TestSync::controllerActions()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    const QString left = temp.path() + QStringLiteral("/L");
    const QString right = temp.path() + QStringLiteral("/R");
    QVERIFY(QDir().mkpath(left));
    QVERIFY(QDir().mkpath(right));
    buildSampleDirs(left, right);

    OperationEngine engine;
    SyncController controller(&engine);
    QVERIFY(!controller.hasResult());

    QString error;
    QVERIFY(!controller.compare(left, left, SyncOptions(), &error));
    QVERIFY(error.contains(QStringLiteral("相同或相互包含")));
    error.clear();
    QVERIFY(!controller.compare(left, left + QStringLiteral("/sub"), SyncOptions(), &error));
    QVERIFY(error.contains(QStringLiteral("不存在")));
    error.clear();
    QVERIFY(!controller.compare(left, temp.path() + QStringLiteral("/nope"), SyncOptions(),
                                &error));
    QVERIFY(error.contains(QStringLiteral("不存在")));

    QSignalSpy compareSpy(&controller, &SyncController::compareChanged);
    QSignalSpy actionSpy(&controller, &SyncController::actionsChanged);
    QVERIFY(controller.compare(left, right, SyncOptions(), &error));
    QVERIFY(error.isEmpty());
    QCOMPARE(compareSpy.count(), 1);
    QVERIFY(controller.hasResult());
    // 左独有 leftOnly.txt、onlyLeftDir；右独有 rightOnly.txt、onlyRightDir；
    // 不同 diff.txt（左较新）；共 5 项有默认动作。
    QCOMPARE(controller.actionableCount(), 5);

    error.clear();
    QVERIFY(!controller.setAction(QStringLiteral("common.txt"), SyncAction::CopyToRight, &error));
    QVERIFY(!error.isEmpty());
    error.clear();
    QVERIFY(!controller.setAction(QStringLiteral("leftOnly.txt"), SyncAction::CopyToLeft, &error));
    QVERIFY(!error.isEmpty());
    error.clear();
    QVERIFY(!controller.setAction(QStringLiteral("ghost.txt"), SyncAction::CopyToRight, &error));
    QVERIFY(!error.isEmpty());
    error.clear();
    QVERIFY(!controller.setAction(QStringLiteral("leftOnly.txt"),
                                  static_cast<SyncAction>(99), &error));
    QVERIFY(!error.isEmpty());

    const int before = actionSpy.count();
    QVERIFY(controller.setAction(QStringLiteral("diff.txt"), SyncAction::CopyToLeft, &error));
    QVERIFY(error.isEmpty());
    QCOMPARE(actionSpy.count(), before + 1);
    QCOMPARE(static_cast<int>(
                 findEntry(controller.entries(), QStringLiteral("diff.txt"))->action),
             static_cast<int>(SyncAction::CopyToLeft));
    // 重复设置同一动作不重复发信号。
    QVERIFY(controller.setAction(QStringLiteral("diff.txt"), SyncAction::CopyToLeft, &error));
    QCOMPARE(actionSpy.count(), before + 1);

    controller.clearActions();
    QCOMPARE(controller.actionableCount(), 0);
    controller.applyDefaultActions();
    QCOMPARE(controller.actionableCount(), 5);
    controller.clear();
    QVERIFY(!controller.hasResult());
    QVERIFY(controller.entries().isEmpty());
}

void TestSync::executeCopiesSelected()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    const QString left = temp.path() + QStringLiteral("/L");
    const QString right = temp.path() + QStringLiteral("/R");
    QVERIFY(QDir().mkpath(left));
    QVERIFY(QDir().mkpath(right));
    writeFile(left + QStringLiteral("/only.txt"), "only-data", 1000);
    writeFile(left + QStringLiteral("/newer.txt"), "NEW", 2000);
    writeFile(right + QStringLiteral("/newer.txt"), "OLD", 1000);
    writeFile(right + QStringLiteral("/extra.txt"), "EXTRA", 1000);
    writeFile(left + QStringLiteral("/conflict.txt"), "LEFT-NEW", 2000);
    writeFile(right + QStringLiteral("/conflict.txt"), "RIGHT-OLD", 1000);
    writeFile(left + QStringLiteral("/onlyLeftDir/child.txt"), "child", 1000);

    OperationEngine engine;
    QSignalSpy finished(&engine, &OperationEngine::taskFinished);
    QSignalSpy conflicts(&engine, &OperationEngine::conflictDetected);
    SyncController controller(&engine);
    QString error;
    QVERIFY2(controller.compare(left, right, SyncOptions(), &error), qPrintable(error));

    controller.clearActions();
    error.clear();
    QCOMPARE(controller.execute(&error), -1);
    QVERIFY(error.contains(QStringLiteral("没有勾选")));

    QVERIFY(controller.setAction(QStringLiteral("only.txt"), SyncAction::CopyToRight, &error));
    QVERIFY(controller.setAction(QStringLiteral("newer.txt"), SyncAction::CopyToRight, &error));
    QVERIFY(controller.setAction(QStringLiteral("conflict.txt"), SyncAction::CopyToRight, &error));
    QVERIFY(controller.setAction(QStringLiteral("onlyLeftDir"), SyncAction::CopyToRight, &error));
    QCOMPARE(controller.execute(&error), 4);
    QVERIFY(error.isEmpty());
    QVERIFY(waitTaskCount(finished, 4));
    QTest::qWait(100);

    QCOMPARE(conflicts.count(), 0);
    QCOMPARE(readFile(right + QStringLiteral("/only.txt")), QByteArray("only-data"));
    QCOMPARE(readFile(right + QStringLiteral("/newer.txt")), QByteArray("NEW"));
    QCOMPARE(readFile(right + QStringLiteral("/conflict.txt")), QByteArray("LEFT-NEW"));
    QCOMPARE(readFile(right + QStringLiteral("/onlyLeftDir/child.txt")), QByteArray("child"));
    // 未勾选的右侧独有项保持原样。
    QCOMPARE(readFile(right + QStringLiteral("/extra.txt")), QByteArray("EXTRA"));
    QVERIFY(!QFileInfo::exists(left + QStringLiteral("/extra.txt")));

    bool allSucceeded = true;
    for (int index = 0; index < finished.count(); ++index) {
        if (!finished.at(index).at(1).toBool()) {
            allSucceeded = false;
        }
    }
    QVERIFY(allSucceeded);

    controller.clearActions();
    QVERIFY(controller.setAction(QStringLiteral("extra.txt"), SyncAction::CopyToLeft, &error));
    QCOMPARE(controller.execute(&error), 1);
    QVERIFY(waitTaskCount(finished, 5));
    QCOMPARE(readFile(left + QStringLiteral("/extra.txt")), QByteArray("EXTRA"));

    // 祖先目录已复制时，子项不再单独入队：再次比较右独有子项并勾选父目录后应只入队 1 个任务。
    writeFile(right + QStringLiteral("/extraDir/a.txt"), "a", 1000);
    writeFile(right + QStringLiteral("/extraDir/sub/b.txt"), "b", 1000);
    QVERIFY(controller.compare(left, right, SyncOptions(), &error));
    controller.clearActions();
    // 右独有目录在比较结果中只有一条（不展开子项），勾选后仅需 1 个任务。
    QVERIFY(controller.setAction(QStringLiteral("extraDir"), SyncAction::CopyToLeft, &error));
    QCOMPARE(controller.execute(&error), 1);
    QVERIFY(waitTaskCount(finished, 6));
    QCOMPARE(readFile(left + QStringLiteral("/extraDir/sub/b.txt")), QByteArray("b"));

    // 重新比较后无差异的项不能设动作；无结果时执行报错。
    SyncController empty(&engine);
    error.clear();
    QCOMPARE(empty.execute(&error), -1);
    QVERIFY(!error.isEmpty());
}

void TestSync::planExportImport()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    const QString left = temp.path() + QStringLiteral("/L");
    const QString right = temp.path() + QStringLiteral("/R");
    QVERIFY(QDir().mkpath(left));
    QVERIFY(QDir().mkpath(right));
    writeFile(left + QStringLiteral("/a.txt"), "a", 1000);
    writeFile(left + QStringLiteral("/b.txt"), "NEW", 2000);
    writeFile(right + QStringLiteral("/b.txt"), "OLD", 1000);
    writeFile(right + QStringLiteral("/c.txt"), "c", 1000);

    OperationEngine engine;
    SyncController controller(&engine);
    QString error;
    QVERIFY(controller.compare(left, right, SyncOptions(), &error));
    // 默认动作：a 左→右、b 左→右（左较新）、c 右→左。
    QVERIFY(controller.setAction(QStringLiteral("a.txt"), SyncAction::CopyToRight, &error));
    QVERIFY(controller.setAction(QStringLiteral("b.txt"), SyncAction::CopyToLeft, &error));
    QVERIFY(controller.setAction(QStringLiteral("c.txt"), SyncAction::CopyToLeft, &error));

    const QString planPath = temp.path() + QStringLiteral("/plan.json");
    QVERIFY2(controller.exportPlan(planPath, &error), qPrintable(error));
    const QJsonDocument doc = QJsonDocument::fromJson(readFile(planPath));
    QVERIFY(doc.isObject());
    QCOMPARE(doc.object().value(QStringLiteral("format")).toString(),
             QStringLiteral("miaolan-sync-plan"));
    QCOMPARE(doc.object().value(QStringLiteral("actions")).toArray().size(), 3);

    controller.clearActions();
    QCOMPARE(controller.actionableCount(), 0);
    QVERIFY2(controller.importPlan(planPath, &error), qPrintable(error));
    QCOMPARE(static_cast<int>(
                 findEntry(controller.entries(), QStringLiteral("a.txt"))->action),
             static_cast<int>(SyncAction::CopyToRight));
    QCOMPARE(static_cast<int>(
                 findEntry(controller.entries(), QStringLiteral("b.txt"))->action),
             static_cast<int>(SyncAction::CopyToLeft));
    QCOMPARE(static_cast<int>(
                 findEntry(controller.entries(), QStringLiteral("c.txt"))->action),
             static_cast<int>(SyncAction::CopyToLeft));

    error.clear();
    QVERIFY(!controller.exportPlan(QString(), &error));
    QVERIFY(!error.isEmpty());
    controller.clearActions();
    error.clear();
    QVERIFY(!controller.exportPlan(planPath + QStringLiteral(".none"), &error));
    QVERIFY(error.contains(QStringLiteral("没有可保存")));
}

void TestSync::planErrors()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    const QString left = temp.path() + QStringLiteral("/L");
    const QString right = temp.path() + QStringLiteral("/R");
    QVERIFY(QDir().mkpath(left));
    QVERIFY(QDir().mkpath(right));
    writeFile(left + QStringLiteral("/a.txt"), "a", 1000);

    OperationEngine engine;
    SyncController controller(&engine);
    QString error;
    QVERIFY(!controller.importPlan(temp.path() + QStringLiteral("/missing.json"), &error));
    QVERIFY(!error.isEmpty());

    const QString badJson = temp.path() + QStringLiteral("/bad.json");
    writeFile(badJson, "not json");
    error.clear();
    QVERIFY(!controller.importPlan(badJson, &error));
    QVERIFY(!error.isEmpty());

    const QString wrongFormat = temp.path() + QStringLiteral("/wrong.json");
    QJsonObject wrongObject;
    wrongObject.insert(QStringLiteral("format"), QStringLiteral("x"));
    writeFile(wrongFormat, QJsonDocument(wrongObject).toJson());
    error.clear();
    QVERIFY(!controller.importPlan(wrongFormat, &error));
    QVERIFY(error.contains(QStringLiteral("同步计划")));

    // 合法计划但含未知路径：已知项按计划套用，未知项忽略。
    SyncPlan plan;
    plan.leftRoot = left;
    plan.rightRoot = right;
    plan.actions.insert(QStringLiteral("a.txt"), SyncAction::CopyToRight);
    plan.actions.insert(QStringLiteral("ghost.txt"), SyncAction::CopyToRight);
    const QString planPath = temp.path() + QStringLiteral("/partial.json");
    writeFile(planPath, QJsonDocument(syncPlanToJson(plan)).toJson());
    QVERIFY2(controller.importPlan(planPath, &error), qPrintable(error));
    const SyncEntry *a = findEntry(controller.entries(), QStringLiteral("a.txt"));
    QVERIFY(a);
    QCOMPARE(static_cast<int>(a->action), static_cast<int>(SyncAction::CopyToRight));
    QVERIFY(!findEntry(controller.entries(), QStringLiteral("ghost.txt")));

    // 计划根目录不可用时失败并给出原因。
    SyncPlan badRoots;
    badRoots.leftRoot = left;
    badRoots.rightRoot = temp.path() + QStringLiteral("/missing");
    const QString badRootsPath = temp.path() + QStringLiteral("/badroots.json");
    writeFile(badRootsPath, QJsonDocument(syncPlanToJson(badRoots)).toJson());
    error.clear();
    QVERIFY(!controller.importPlan(badRootsPath, &error));
    QVERIFY(error.contains(QStringLiteral("不存在")));
}

QTEST_GUILESS_MAIN(TestSync)
#include "test_sync.moc"
