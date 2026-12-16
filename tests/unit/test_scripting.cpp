#include "commands/CommandRegistry.h"
#include "commands/PaneController.h"
#include "commands/ScriptController.h"
#include "commands/WorkspaceController.h"
#include "domain/LayoutConfig.h"
#include "domain/PaneState.h"
#include "domain/TabState.h"
#include "services/filesystem/DirectoryLoader.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSignalSpy>
#include <QStringList>
#include <QTemporaryDir>
#include <QVariantList>
#include <QtTest>

using namespace miaolan;
using namespace miaolan::commands;
using namespace miaolan::services;

namespace {

void writeFile(const QString &path, const QByteArray &data)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile file(path);
    if (file.open(QIODevice::WriteOnly)) {
        file.write(data);
        file.close();
    }
}

domain::TabState makeTab(const QString &path)
{
    domain::TabState tab;
    tab.path = path;
    return tab;
}

bool waitPaneLoaded(PaneController *pane, const QString &expectedPath, int timeoutMs = 5000)
{
    return QTest::qWaitFor(
        [pane, &expectedPath]() {
            return pane->currentTab().path == expectedPath && !pane->isLoading();
        },
        timeoutMs);
}

} // namespace

class TestScripting : public QObject
{
    Q_OBJECT

private slots:
    void availabilityMatchesBuild();
    void scriptExecution();
    void scriptFileHandling();
    void paneSnapshot();
};

void TestScripting::availabilityMatchesBuild()
{
    CommandRegistry registry;
    ScriptController controller(&registry, nullptr);
    QCOMPARE(ScriptController::isCompiledIn(), controller.isAvailable());
    if (!controller.isAvailable()) {
        QString error;
        QVERIFY(!controller.runScript(QStringLiteral("1 + 1"), &error).isValid());
        QVERIFY2(error.contains(QStringLiteral("未启用脚本扩展")), qPrintable(error));
        error.clear();
        QVERIFY(!controller.runFile(QStringLiteral("/no/such/file.js"), &error).isValid());
        QVERIFY2(error.contains(QStringLiteral("未启用脚本扩展")), qPrintable(error));
        return;
    }
    QString error;
    QCOMPARE(controller.runScript(QStringLiteral("2 * 3"), &error).toInt(), 6);
    QVERIFY(error.isEmpty());
}

void TestScripting::scriptExecution()
{
    CommandRegistry registry;
    int hits = 0;
    registry.registerCommand(QStringLiteral("test.ping"), QStringLiteral("Ping"),
                             [&hits]() { ++hits; });
    ScriptController controller(&registry, nullptr);
    if (!controller.isAvailable()) {
        QSKIP("当前构建未启用脚本扩展（默认 OFF）");
    }
    QSignalSpy outputSpy(&controller, &ScriptController::outputLine);
    QString error;
    const QVariant value = controller.runScript(
        QStringLiteral("miaolan.log('hello'); miaolan.execute('test.ping'); 1 + 2"), &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QCOMPARE(value.toInt(), 3);
    QCOMPARE(hits, 1);
    QCOMPARE(outputSpy.count(), 1);
    QCOMPARE(outputSpy.at(0).at(0).toString(), QStringLiteral("hello"));

    const QVariantList ids =
        controller.runScript(QStringLiteral("miaolan.commands()"), &error).toList();
    QVERIFY(error.isEmpty());
    QVERIFY(ids.contains(QVariant(QStringLiteral("test.ping"))));

    // 未知命令与空 ID 返回 false，不抛异常。
    QCOMPARE(controller.runScript(QStringLiteral("miaolan.execute('no.such.command')"), &error)
                 .toBool(),
             false);
    QVERIFY(error.isEmpty());
    QCOMPARE(controller.runScript(QStringLiteral("miaolan.execute('   ')"), &error).toBool(), false);
    QVERIFY(error.isEmpty());
    QCOMPARE(hits, 1);

    // 语法错误与运行时异常均返回中文错误。
    error.clear();
    QVERIFY(!controller.runScript(QStringLiteral("function ("), &error).isValid());
    QVERIFY2(error.contains(QStringLiteral("脚本错误")), qPrintable(error));
    error.clear();
    QVERIFY(!controller.runScript(QStringLiteral("throw new Error('boom')"), &error).isValid());
    QVERIFY2(error.contains(QStringLiteral("boom")), qPrintable(error));

    // 失败后引擎仍可继续执行。
    error.clear();
    QCOMPARE(controller.runScript(QStringLiteral("'ok'"), &error).toString(), QStringLiteral("ok"));
    QVERIFY(error.isEmpty());
}

void TestScripting::scriptFileHandling()
{
    CommandRegistry registry;
    ScriptController controller(&registry, nullptr);
    if (!controller.isAvailable()) {
        QSKIP("当前构建未启用脚本扩展（默认 OFF）");
    }
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    const QString scriptPath = temp.path() + QStringLiteral("/demo.js");
    writeFile(scriptPath, "var a = 40; a + 2");
    QString error;
    QCOMPARE(controller.readScriptFile(scriptPath, &error), QStringLiteral("var a = 40; a + 2"));
    QVERIFY(error.isEmpty());
    QCOMPARE(controller.runFile(scriptPath, &error).toInt(), 42);
    QVERIFY(error.isEmpty());

    error.clear();
    QVERIFY(!controller.runFile(temp.path() + QStringLiteral("/missing.js"), &error).isValid());
    QVERIFY2(error.contains(QStringLiteral("不存在")), qPrintable(error));
    error.clear();
    QVERIFY(!controller.runFile(QStringLiteral("  "), &error).isValid());
    QVERIFY2(error.contains(QStringLiteral("为空")), qPrintable(error));

    const QString emptyPath = temp.path() + QStringLiteral("/empty.js");
    writeFile(emptyPath, QByteArray());
    error.clear();
    controller.runFile(emptyPath, &error);
    QVERIFY(error.isEmpty());

    const QString bigPath = temp.path() + QStringLiteral("/big.js");
    writeFile(bigPath, QByteArray(1024 * 1024 + 1, 'a'));
    error.clear();
    QVERIFY(!controller.runFile(bigPath, &error).isValid());
    QVERIFY2(error.contains(QStringLiteral("过大")), qPrintable(error));
}

void TestScripting::paneSnapshot()
{
    ScriptController probe(nullptr, nullptr);
    if (!probe.isAvailable()) {
        QSKIP("当前构建未启用脚本扩展（默认 OFF）");
    }
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    const QString dirA = temp.path() + QStringLiteral("/Alpha");
    const QString dirB = temp.path() + QStringLiteral("/Beta");
    QVERIFY(QDir().mkpath(dirA));
    QVERIFY(QDir().mkpath(dirB));
    writeFile(dirA + QStringLiteral("/one.txt"), "1");
    writeFile(dirA + QStringLiteral("/two.txt"), "2");

    domain::LayoutConfig initial;
    initial.dualPane = true;
    initial.activePane = 0;
    initial.panes[0].tabs = QList<domain::TabState>{makeTab(dirA), makeTab(dirB)};
    initial.panes[0].activeTab = 0;
    initial.panes[1].tabs = QList<domain::TabState>{makeTab(dirB)};
    initial.panes[1].activeTab = 0;

    DirectoryLoader loader;
    WorkspaceController workspace(&loader, nullptr, nullptr, nullptr, initial);
    PaneController *left = workspace.pane(0);
    PaneController *right = workspace.pane(1);
    QVERIFY(left && right);
    QVERIFY(waitPaneLoaded(left, dirA));
    QVERIFY(waitPaneLoaded(right, dirB));
    QVERIFY(QTest::qWaitFor([left]() { return !left->viewOrder().order.isEmpty(); }, 5000));
    left->selectAll();
    QCOMPARE(left->selectedNames().size(), 2);

    ScriptController controller(nullptr, &workspace);
    QString error;
    const QVariant value = controller.runScript(
        QStringLiteral("var p = miaolan.activePane(); "
                       "p.path + '|' + p.tabCount + '|' + p.selected.length + '|' + p.active + '|' "
                       "+ miaolan.pane(1).path"),
        &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QCOMPARE(value.toString(), dirA + QStringLiteral("|2|2|true|") + dirB);
}

QTEST_GUILESS_MAIN(TestScripting)

#include "test_scripting.moc"
