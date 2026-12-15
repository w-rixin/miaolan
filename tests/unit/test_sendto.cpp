#include "commands/SendToController.h"
#include "domain/SendToTarget.h"
#include "services/settings/SettingsStore.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonObject>
#include <QJsonValue>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QStringList>
#include <QTemporaryDir>
#include <QtTest>

using namespace miaolan;

class TestSendTo : public QObject
{
    Q_OBJECT

private slots:
    void targetValidation();
    void argumentExpansion();
    void controllerCrudAndPersistence();
    void loadIgnoresDamagedEntries();
    void persistFailureRollsBack();
    void runErrorsAndLaunch();
};

void TestSendTo::targetValidation()
{
    QCOMPARE(domain::normalizeSendToId(QStringLiteral("  open-term_1 ")),
             QStringLiteral("open-term_1"));
    QVERIFY(domain::normalizeSendToId(QString()).isEmpty());
    QVERIFY(domain::normalizeSendToId(QStringLiteral("bad id")).isEmpty());
    QVERIFY(domain::normalizeSendToId(QStringLiteral("bad/id")).isEmpty());
    QVERIFY(domain::normalizeSendToId(QString(65, QLatin1Char('a'))).isEmpty());

    QCOMPARE(domain::normalizeSendToName(QStringLiteral("  在终端打开  ")),
             QStringLiteral("在终端打开"));
    QVERIFY(domain::normalizeSendToName(QString()).isEmpty());
    QVERIFY(domain::normalizeSendToName(QStringLiteral("a\nb")).isEmpty());
    QVERIFY(domain::normalizeSendToName(QString(65, QLatin1Char('a'))).isEmpty());

    QVERIFY(domain::isValidSendToCommand(QStringLiteral("kate")));
    QVERIFY(domain::isValidSendToCommand(QStringLiteral("/usr/bin/xdg-open")));
    QVERIFY(!domain::isValidSendToCommand(QStringLiteral("  ")));
    QVERIFY(!domain::isValidSendToCommand(QStringLiteral("bad\ncmd")));
    QVERIFY(domain::isValidSendToArgument(QStringLiteral("--file=%f")));
    QVERIFY(!domain::isValidSendToArgument(QString(4097, QLatin1Char('x'))));
    QVERIFY(!domain::isValidSendToArgument(QString(1, QChar(0))));

    domain::SendToTarget target;
    target.id = QStringLiteral("open-terminal");
    target.name = QStringLiteral("在终端中打开");
    target.command = QStringLiteral("/usr/bin/x-terminal-emulator");
    target.arguments = QStringList{QStringLiteral("%d")};
    QVERIFY(target.isValid());

    const domain::SendToTarget roundTrip =
        domain::SendToTarget::fromJson(target.toJson());
    QVERIFY(roundTrip.isValid());
    QVERIFY(roundTrip == target);

    // 缺失/类型错误的字段一律解析为无效目标。
    QJsonObject bad = target.toJson();
    bad.remove(QStringLiteral("command"));
    QVERIFY(!domain::SendToTarget::fromJson(bad).isValid());

    bad = target.toJson();
    bad.insert(QStringLiteral("name"), 42);
    QVERIFY(!domain::SendToTarget::fromJson(bad).isValid());

    bad = target.toJson();
    bad.insert(QStringLiteral("arguments"), QStringLiteral("not-array"));
    QVERIFY(!domain::SendToTarget::fromJson(bad).isValid());

    bad = target.toJson();
    bad.insert(QStringLiteral("arguments"), QJsonArray{QStringLiteral("%f"), 7});
    QVERIFY(!domain::SendToTarget::fromJson(bad).isValid());

    bad = target.toJson();
    bad.insert(QStringLiteral("id"), QStringLiteral("../evil"));
    QVERIFY(!domain::SendToTarget::fromJson(bad).isValid());

    bad = target.toJson();
    bad.insert(QStringLiteral("command"), QStringLiteral("bad\ncmd"));
    QVERIFY(!domain::SendToTarget::fromJson(bad).isValid());
}

void TestSendTo::argumentExpansion()
{
    // 独立 %f 展开为多个路径参数；内嵌 %f 对每个路径各生成一个参数。
    QCOMPARE(domain::expandSendToArguments(
                 QStringList{QStringLiteral("%f"), QStringLiteral("-v")},
                 QStringList{QStringLiteral("/a/x.txt"), QStringLiteral("/b/y.md")},
                 QStringLiteral("/a")),
             (QStringList{QStringLiteral("/a/x.txt"), QStringLiteral("/b/y.md"),
                          QStringLiteral("-v")}));
    QCOMPARE(domain::expandSendToArguments(
                 QStringList{QStringLiteral("--file=%f"), QStringLiteral("-d")},
                 QStringList{QStringLiteral("/a/x.txt"), QStringLiteral("/b/y.md")},
                 QStringLiteral("/a")),
             (QStringList{QStringLiteral("--file=/a/x.txt"), QStringLiteral("--file=/b/y.md"),
                          QStringLiteral("-d")}));

    // %d 当前目录、%n 首个选中项名称、%% 字面百分号、%%f 不算占位符。
    QCOMPARE(domain::expandSendToArguments(
                 QStringList{QStringLiteral("--file=%f"), QStringLiteral("%d"),
                             QStringLiteral("%n"), QStringLiteral("100%%"),
                             QStringLiteral("%%f")},
                 QStringList{QStringLiteral("/a/x.txt")}, QStringLiteral(" /a ")),
             (QStringList{QStringLiteral("--file=/a/x.txt"), QStringLiteral("/a"),
                          QStringLiteral("x.txt"), QStringLiteral("100%"),
                          QStringLiteral("%f")}));

    // 多文件时 %n 固定取首个选中项名称；首项为根目录时退化为路径本身。
    QCOMPARE(domain::expandSendToArguments(
                 QStringList{QStringLiteral("%n=%f")},
                 QStringList{QStringLiteral("/a/x.txt"), QStringLiteral("/b/y.txt")},
                 QStringLiteral("/a")),
             (QStringList{QStringLiteral("x.txt=/a/x.txt"), QStringLiteral("x.txt=/b/y.txt")}));
    QCOMPARE(domain::expandSendToArguments(QStringList{QStringLiteral("%n=%f")},
                                           QStringList{QStringLiteral("/")}, QString()),
             QStringList{QStringLiteral("/=/")});

    // 未出现 %f 时自动在末尾追加所有选中路径。
    QCOMPARE(domain::expandSendToArguments(QStringList{QStringLiteral("-rf")},
                                           QStringList{QStringLiteral("/a"), QStringLiteral("/b")},
                                           QStringLiteral("/")),
             (QStringList{QStringLiteral("-rf"), QStringLiteral("/a"), QStringLiteral("/b")}));

    // paths 为空时 %f 展开为空串。
    QCOMPARE(domain::expandSendToArguments(QStringList{QStringLiteral("--file=%f")}, QStringList(),
                                           QStringLiteral("/a")),
             QStringList{QStringLiteral("--file=")});

    // 未识别占位符与结尾孤立 % 原样保留。
    QCOMPARE(domain::expandSendToArguments(
                 QStringList{QStringLiteral("%z"), QStringLiteral("tail%")},
                 QStringList{QStringLiteral("/a")}, QStringLiteral("/a")),
             (QStringList{QStringLiteral("%z"), QStringLiteral("tail%"),
                          QStringLiteral("/a")}));
}

void TestSendTo::controllerCrudAndPersistence()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    const QString configDir = temp.path() + QStringLiteral("/cfg");
    services::SettingsStore store(configDir);
    QString error;
    QVERIFY(store.open(&error));

    commands::SendToController controller(&store);
    QSignalSpy changed(&controller, &commands::SendToController::targetsChanged);
    controller.load();
    QVERIFY(controller.targets().isEmpty());

    // 校验失败：空名称、空命令、非法参数。
    domain::SendToTarget invalid;
    invalid.id = QStringLiteral("bad");
    invalid.name = QStringLiteral("  ");
    invalid.command = QStringLiteral("kate");
    QVERIFY(controller.addTarget(invalid, &error).isEmpty());
    QVERIFY(!error.isEmpty());
    invalid.name = QStringLiteral("合法名称");
    invalid.command = QStringLiteral(" ");
    error.clear();
    QVERIFY(controller.addTarget(invalid, &error).isEmpty());
    QVERIFY(!error.isEmpty());
    invalid.command = QStringLiteral("kate");
    QStringList tooMany;
    for (int i = 0; i < 33; ++i) {
        tooMany.append(QStringLiteral("x"));
    }
    invalid.arguments = tooMany;
    error.clear();
    QVERIFY(controller.addTarget(invalid, &error).isEmpty());
    QVERIFY(!error.isEmpty());
    QCOMPARE(changed.count(), 0);

    domain::SendToTarget terminal;
    terminal.id = QStringLiteral("open-terminal");
    terminal.name = QStringLiteral("在终端中打开");
    terminal.command = QStringLiteral("/usr/bin/x-terminal-emulator");
    error.clear();
    terminal.arguments = QStringList{QStringLiteral("--working-directory=%d")};
    QCOMPARE(controller.addTarget(terminal, &error), QStringLiteral("open-terminal"));
    QVERIFY(error.isEmpty());
    QCOMPARE(changed.count(), 1);
    QCOMPARE(controller.targets().size(), 1);
    QVERIFY(controller.contains(QStringLiteral("open-terminal")));
    QVERIFY(controller.targetFor(QStringLiteral("open-terminal")) == terminal);

    // 同名拒绝。
    domain::SendToTarget duplicateName;
    duplicateName.id = QStringLiteral("other");
    duplicateName.name = QStringLiteral("在终端中打开");
    duplicateName.command = QStringLiteral("kate");
    error.clear();
    QVERIFY(controller.addTarget(duplicateName, &error).isEmpty());
    QVERIFY(error.contains(QStringLiteral("同名")));

    // 传入的 id 被占用时自动生成新 id。
    domain::SendToTarget kate;
    kate.id = QStringLiteral("open-terminal");
    kate.name = QStringLiteral("用 Kate 打开");
    kate.command = QStringLiteral("kate");
    kate.arguments = QStringList{QStringLiteral("%f")};
    const QString kateId = controller.addTarget(kate, &error);
    QVERIFY(!kateId.isEmpty());
    QVERIFY(kateId != QStringLiteral("open-terminal"));
    QCOMPARE(controller.targets().size(), 2);
    QVERIFY(controller.contains(kateId));

    // 更新：按 id 替换，保留原 id；重名与未知 id 失败。
    domain::SendToTarget updated = kate;
    updated.id = kateId;
    updated.name = QStringLiteral("用 Kate 编辑");
    updated.command = QStringLiteral("/usr/bin/kate");
    updated.arguments = QStringList{QStringLiteral("--new"), QStringLiteral("%f")};
    QVERIFY(controller.updateTarget(updated, &error));
    QVERIFY(controller.targetFor(kateId) == updated);

    domain::SendToTarget clash = updated;
    clash.name = QStringLiteral("在终端中打开");
    error.clear();
    QVERIFY(!controller.updateTarget(clash, &error));
    QVERIFY(error.contains(QStringLiteral("同名")));
    QVERIFY(controller.targetFor(kateId) == updated);

    domain::SendToTarget ghost = updated;
    ghost.id = QStringLiteral("ghost");
    error.clear();
    QVERIFY(!controller.updateTarget(ghost, &error));
    QVERIFY(!error.isEmpty());

    // 跨重启保留（含顺序与参数）。
    const QList<domain::SendToTarget> beforeRestart = controller.targets();
    QCOMPARE(beforeRestart.size(), 2);
    services::SettingsStore reloadedStore(configDir);
    QVERIFY(reloadedStore.open(&error));
    commands::SendToController reloaded(&reloadedStore);
    reloaded.load();
    QCOMPARE(reloaded.targets().size(), 2);
    for (int i = 0; i < beforeRestart.size(); ++i) {
        QVERIFY(reloaded.targets().at(i) == beforeRestart.at(i));
    }

    // 删除未知项失败；删除已有项成功并落盘。
    error.clear();
    QVERIFY(!controller.removeTarget(QStringLiteral("missing"), &error));
    QVERIFY(!error.isEmpty());
    QVERIFY(controller.removeTarget(QStringLiteral("open-terminal"), &error));
    QCOMPARE(controller.targets().size(), 1);
    QVERIFY(!controller.contains(QStringLiteral("open-terminal")));
    QVERIFY(store.value(QStringLiteral("sendTo")).isArray());

    services::SettingsStore afterDeleteDir(configDir);
    QVERIFY(afterDeleteDir.open(&error));
    commands::SendToController afterDelete(&afterDeleteDir);
    afterDelete.load();
    QCOMPARE(afterDelete.targets().size(), 1);
    QCOMPARE(afterDelete.targets().first().id, kateId);
}

void TestSendTo::loadIgnoresDamagedEntries()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    services::SettingsStore store(temp.path() + QStringLiteral("/cfg"));
    QString error;
    QVERIFY(store.open(&error));

    QJsonObject valid;
    valid.insert(QStringLiteral("id"), QStringLiteral("kate"));
    valid.insert(QStringLiteral("name"), QStringLiteral("Kate"));
    valid.insert(QStringLiteral("command"), QStringLiteral("kate"));
    valid.insert(QStringLiteral("arguments"), QJsonArray{QStringLiteral("%f")});

    QJsonObject invalid;
    invalid.insert(QStringLiteral("id"), QStringLiteral("broken"));
    invalid.insert(QStringLiteral("name"), QStringLiteral("Broken"));
    invalid.insert(QStringLiteral("command"), QString());

    QJsonArray array;
    array.append(QStringLiteral("not-an-object"));
    array.append(invalid);
    array.append(valid);
    array.append(valid); // 重复 id
    array.append(QJsonObject());
    store.setValue(QStringLiteral("sendTo"), array);
    QVERIFY(store.save(&error));

    commands::SendToController controller(&store);
    controller.load();
    QCOMPARE(controller.targets().size(), 1);
    QCOMPARE(controller.targets().first().id, QStringLiteral("kate"));

    // 非数组的 sendTo 值直接忽略。
    services::SettingsStore other(temp.path() + QStringLiteral("/cfg2"));
    QVERIFY(other.open(&error));
    other.setValue(QStringLiteral("sendTo"), QStringLiteral("oops"));
    QVERIFY(other.save(&error));
    commands::SendToController otherController(&other);
    otherController.load();
    QVERIFY(otherController.targets().isEmpty());
}

void TestSendTo::persistFailureRollsBack()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    services::SettingsStore store(temp.path() + QStringLiteral("/cfg"));
    QString error;
    QVERIFY(store.open(&error));

    commands::SendToController controller(&store);
    domain::SendToTarget first;
    first.id = QStringLiteral("first");
    first.name = QStringLiteral("第一个");
    first.command = QStringLiteral("kate");
    QVERIFY(!controller.addTarget(first, &error).isEmpty());

    const QList<domain::SendToTarget> before = controller.targets();
    const QJsonValue beforeValue = store.value(QStringLiteral("sendTo"));
    // 配置路径被目录占住 → 写入失败，内存与设置根对象均回滚。
    QVERIFY(QFile::remove(store.filePath()));
    QVERIFY(QDir().mkpath(store.filePath()));

    domain::SendToTarget second;
    second.id = QStringLiteral("second");
    second.name = QStringLiteral("第二个");
    second.command = QStringLiteral("kate");
    error.clear();
    QVERIFY(controller.addTarget(second, &error).isEmpty());
    QVERIFY(!error.isEmpty());
    QVERIFY(controller.targets() == before);
    QVERIFY(store.value(QStringLiteral("sendTo")) == beforeValue);

    error.clear();
    QVERIFY(!controller.removeTarget(QStringLiteral("first"), &error));
    QVERIFY(controller.targets() == before);

    domain::SendToTarget modified = first;
    modified.name = QStringLiteral("改名");
    error.clear();
    QVERIFY(!controller.updateTarget(modified, &error));
    QVERIFY(controller.targets() == before);

    commands::SendToController noSettings(nullptr);
    QVERIFY(noSettings.addTarget(first, &error).isEmpty());
    QVERIFY(!error.isEmpty());
    error.clear();
    QVERIFY(!noSettings.run(QStringLiteral("first"), QStringList{QStringLiteral("/tmp")},
                            QStringLiteral("/tmp"), &error));
    QVERIFY(!error.isEmpty());
}

void TestSendTo::runErrorsAndLaunch()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    services::SettingsStore store(temp.path() + QStringLiteral("/cfg"));
    QString error;
    QVERIFY(store.open(&error));

    commands::SendToController controller(&store);
    domain::SendToTarget missing;
    missing.id = QStringLiteral("missing");
    missing.name = QStringLiteral("缺失程序");
    missing.command = QStringLiteral("/nonexistent/miaolan-no-such-program");
    missing.arguments = QStringList{QStringLiteral("%f")};
    QVERIFY(!controller.addTarget(missing, &error).isEmpty());

    // 未知目标与不存在的可执行文件都给出中文错误。
    error.clear();
    QVERIFY(!controller.run(QStringLiteral("nope"), QStringList{QStringLiteral("/tmp")},
                            QStringLiteral("/tmp"), &error));
    QVERIFY(!error.isEmpty());
    error.clear();
    QVERIFY(!controller.run(QStringLiteral("missing"), QStringList{QStringLiteral("/tmp")},
                            QStringLiteral("/tmp"), &error));
    QVERIFY(error.contains(QStringLiteral("可执行")));

    // 没有路径也没有工作目录 → 失败。
    const QString truePath = QStandardPaths::findExecutable(QStringLiteral("true"));
    if (truePath.isEmpty()) {
        return; // 精简环境无 true 命令：仅验证错误分支
    }
    domain::SendToTarget ok;
    ok.id = QStringLiteral("ok");
    ok.name = QStringLiteral("真命令");
    ok.command = truePath;
    ok.arguments = QStringList{QStringLiteral("%f")};
    QCOMPARE(controller.addTarget(ok, &error), QStringLiteral("ok"));

    error.clear();
    QVERIFY(!controller.run(QStringLiteral("ok"), QStringList(), QString(), &error));
    QVERIFY(!error.isEmpty());

    // 正常启动：paths 为空时以工作目录作为唯一路径；成功启动返回 true。
    error.clear();
    QVERIFY(controller.run(QStringLiteral("ok"), QStringList(), temp.path(), &error));
    QVERIFY(error.isEmpty());

    // 相对路径命令按工作目录解析：存在则可启动，不存在则报错。
    domain::SendToTarget relative;
    relative.id = QStringLiteral("relative");
    relative.name = QStringLiteral("相对路径");
    relative.command = QStringLiteral("./no-such-bin");
    QCOMPARE(controller.addTarget(relative, &error), QStringLiteral("relative"));
    error.clear();
    QVERIFY(!controller.run(QStringLiteral("relative"), QStringList{QStringLiteral("/tmp")},
                            temp.path(), &error));
    QVERIFY(error.contains(QStringLiteral("可执行")));
}

QTEST_GUILESS_MAIN(TestSendTo)
#include "test_sendto.moc"
