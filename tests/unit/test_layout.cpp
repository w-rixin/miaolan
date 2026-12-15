#include "commands/LayoutController.h"
#include "commands/PaneController.h"
#include "commands/WorkspaceController.h"
#include "domain/LayoutConfig.h"
#include "domain/PaneState.h"
#include "domain/TabState.h"
#include "services/filesystem/DirectoryLoader.h"
#include "services/settings/SettingsStore.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonObject>
#include <QJsonValue>
#include <QSignalSpy>
#include <QStringList>
#include <QTemporaryDir>
#include <QtTest>

using namespace miaolan;
using namespace miaolan::commands;
using namespace miaolan::domain;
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

TabState makeTab(const QString &path)
{
    TabState tab;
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

class TestLayout : public QObject
{
    Q_OBJECT

private slots:
    void paneApplyState();
    void workspaceApplyLayout();
    void layoutControllerPersistence();
    void layoutControllerValidationAndRollback();
};

void TestLayout::paneApplyState()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    const QString dirA = temp.path() + QStringLiteral("/A");
    const QString dirB = temp.path() + QStringLiteral("/B");
    QVERIFY(QDir().mkpath(dirA));
    QVERIFY(QDir().mkpath(dirB));
    writeFile(dirA + QStringLiteral("/one.txt"), "1");
    writeFile(dirB + QStringLiteral("/two.txt"), "22");

    DirectoryLoader loader;
    PaneController pane(&loader, PaneState());
    pane.openPath(dirA);
    QVERIFY(waitPaneLoaded(&pane, dirA));
    QVERIFY(QTest::qWaitFor([&pane]() { return !pane.viewOrder().order.isEmpty(); }, 5000));
    pane.selectAll();
    QVERIFY(!pane.selectedNames().isEmpty());

    QSignalSpy tabSpy(&pane, &PaneController::tabListChanged);
    QSignalSpy currentSpy(&pane, &PaneController::currentTabChanged);
    QSignalSpy viewStateSpy(&pane, &PaneController::viewStateChanged);
    QSignalSpy selectionSpy(&pane, &PaneController::selectionChanged);

    PaneState state;
    TabState first = makeTab(dirA);
    first.viewMode = ViewMode::Icons;
    first.quickFilter = QStringLiteral("one");
    first.typeFilter = QStringLiteral("documents");
    first.showHidden = true;
    first.groupBy = GroupBy::Kind;
    TabState second = makeTab(dirB);
    second.sortField = SortField::Size;
    second.sortOrder = SortOrder::Descending;
    state.tabs = QList<TabState>{first, second};
    state.activeTab = 1;
    state.treeVisible = true;

    pane.applyState(state);
    QVERIFY(tabSpy.count() >= 1);
    QVERIFY(currentSpy.count() >= 1);
    QVERIFY(viewStateSpy.count() >= 1);
    QVERIFY(selectionSpy.count() >= 1);
    QVERIFY(pane.selectedNames().isEmpty());
    QCOMPARE(pane.state().tabs.size(), 2);
    QCOMPARE(pane.state().activeTab, 1);
    QVERIFY(pane.state().treeVisible);
    QVERIFY(pane.state().tabs.at(0).showHidden);
    QCOMPARE(pane.state().tabs.at(0).quickFilter, QStringLiteral("one"));
    QCOMPARE(pane.state().tabs.at(0).typeFilter, QStringLiteral("documents"));
    QCOMPARE(static_cast<int>(pane.state().tabs.at(0).viewMode),
             static_cast<int>(ViewMode::Icons));
    QCOMPARE(pane.currentTab().path, dirB);
    QCOMPARE(static_cast<int>(pane.currentTab().sortField),
             static_cast<int>(SortField::Size));
    QCOMPARE(static_cast<int>(pane.currentTab().sortOrder),
             static_cast<int>(SortOrder::Descending));
    QVERIFY(waitPaneLoaded(&pane, dirB));
    QVERIFY(QTest::qWaitFor([&pane]() { return pane.viewOrder().order.size() == 1; }, 5000));

    // 空白路径的标签回退主目录，越界的活动标签夹紧到末尾。
    PaneState malformed;
    TabState blank = makeTab(QStringLiteral("   "));
    malformed.tabs = QList<TabState>{makeTab(dirA), blank};
    malformed.activeTab = 99;
    pane.applyState(malformed);
    QCOMPARE(pane.state().activeTab, 1);
    QVERIFY(!pane.currentTab().path.trimmed().isEmpty());

    // 空面板回退为单标签主目录。
    PaneState empty;
    pane.applyState(empty);
    QCOMPARE(pane.state().tabs.size(), 1);
    QCOMPARE(pane.state().activeTab, 0);
    QVERIFY(!pane.currentTab().path.isEmpty());
}

void TestLayout::workspaceApplyLayout()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    const QString dirA = temp.path() + QStringLiteral("/A");
    const QString dirB = temp.path() + QStringLiteral("/B");
    const QString dirC = temp.path() + QStringLiteral("/C");
    QVERIFY(QDir().mkpath(dirA));
    QVERIFY(QDir().mkpath(dirB));
    QVERIFY(QDir().mkpath(dirC));

    LayoutConfig initial;
    initial.dualPane = true;
    initial.activePane = 0;
    initial.splitterSizes = QList<int>{560, 640};
    initial.panes[0].tabs = QList<TabState>{makeTab(dirA)};
    initial.panes[1].tabs = QList<TabState>{makeTab(dirB)};

    DirectoryLoader loader;
    WorkspaceController workspace(&loader, nullptr, nullptr, nullptr, initial);
    PaneController *left = workspace.pane(0);
    PaneController *right = workspace.pane(1);
    QVERIFY(left && right);
    QVERIFY(waitPaneLoaded(left, dirA));
    QVERIFY(waitPaneLoaded(right, dirB));

    QSignalSpy layoutAppliedSpy(&workspace, &WorkspaceController::layoutApplied);
    QSignalSpy dualSpy(&workspace, &WorkspaceController::dualPaneChanged);
    QSignalSpy activeSpy(&workspace, &WorkspaceController::activePaneChanged);
    QSignalSpy previewSpy(&workspace, &WorkspaceController::previewVisibleChanged);

    LayoutConfig target;
    target.dualPane = true;
    target.activePane = 1;
    target.previewVisible = true;
    target.splitterSizes = QList<int>{700, 500};
    target.panes[0].tabs = QList<TabState>{makeTab(dirC), makeTab(dirA)};
    target.panes[0].activeTab = 1;
    target.panes[0].treeVisible = true;
    target.panes[1].tabs = QList<TabState>{makeTab(dirB)};

    workspace.applyLayout(target);
    QCOMPARE(layoutAppliedSpy.count(), 1);
    QCOMPARE(dualSpy.count(), 0);
    QCOMPARE(activeSpy.count(), 1);
    QCOMPARE(activeSpy.last().at(0).toInt(), 1);
    QCOMPARE(previewSpy.count(), 1);
    QVERIFY(previewSpy.last().at(0).toBool());
    QVERIFY(workspace.previewVisible());
    QCOMPARE(workspace.activePane(), 1);
    QVERIFY(workspace.splitterSizes() == (QList<int>{700, 500}));
    QCOMPARE(left->state().tabs.size(), 2);
    QCOMPARE(left->state().activeTab, 1);
    QVERIFY(left->state().treeVisible);
    QCOMPARE(left->currentTab().path, dirA);
    QCOMPARE(right->currentTab().path, dirB);
    QVERIFY(waitPaneLoaded(left, dirA));
    QVERIFY(waitPaneLoaded(right, dirB));

    // 工作区快照反映当前状态，且预览可见性经 JSON 往返保留。
    const LayoutConfig snapshot = workspace.layout();
    QCOMPARE(snapshot.previewVisible, true);
    QCOMPARE(snapshot.activePane, 1);
    QVERIFY(snapshot.splitterSizes == (QList<int>{700, 500}));
    QCOMPARE(snapshot.panes[0].tabs.size(), 2);
    const LayoutConfig roundTrip = LayoutConfig::fromJson(snapshot.toJson());
    QCOMPARE(roundTrip.previewVisible, true);
    QCOMPARE(roundTrip.activePane, 1);
    QVERIFY(roundTrip.splitterSizes == snapshot.splitterSizes);

    // 单栏布局：活动面板夹紧到 0；非法分栏比例忽略并保留既有比例。
    LayoutConfig single = target;
    single.dualPane = false;
    single.activePane = 1;
    single.previewVisible = false;
    single.splitterSizes = QList<int>{-5, 0};
    single.panes[0].tabs = QList<TabState>{makeTab(dirA)};
    single.panes[0].activeTab = 0;
    workspace.applyLayout(single);
    QVERIFY(!workspace.dualPane());
    QCOMPARE(workspace.activePane(), 0);
    QVERIFY(!workspace.previewVisible());
    QVERIFY(workspace.splitterSizes() == (QList<int>{700, 500}));
    QCOMPARE(left->state().tabs.size(), 1);
    QCOMPARE(left->currentTab().path, dirA);
    QVERIFY(waitPaneLoaded(left, dirA));

    // 恢复双栏并切到右侧面板。
    LayoutConfig dualAgain = single;
    dualAgain.dualPane = true;
    dualAgain.activePane = 1;
    dualAgain.splitterSizes = QList<int>{620, 580};
    workspace.applyLayout(dualAgain);
    QVERIFY(workspace.dualPane());
    QCOMPARE(workspace.activePane(), 1);
    QVERIFY(workspace.splitterSizes() == (QList<int>{620, 580}));
    QVERIFY(waitPaneLoaded(left, dirA));
    QVERIFY(waitPaneLoaded(right, dirB));
}

void TestLayout::layoutControllerPersistence()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    const QString configDir = temp.path() + QStringLiteral("/config");
    const QString dirA = temp.path() + QStringLiteral("/A");
    const QString dirB = temp.path() + QStringLiteral("/B");
    QVERIFY(QDir().mkpath(dirA));
    QVERIFY(QDir().mkpath(dirB));
    writeFile(dirA + QStringLiteral("/a.txt"), "a");
    writeFile(dirB + QStringLiteral("/b.txt"), "b");

    LayoutConfig initial;
    initial.dualPane = true;
    initial.activePane = 0;
    initial.previewVisible = false;
    initial.splitterSizes = QList<int>{600, 600};
    initial.panes[0].tabs = QList<TabState>{makeTab(dirA)};
    initial.panes[1].tabs = QList<TabState>{makeTab(dirB)};

    SettingsStore settings(configDir);
    QString error;
    QVERIFY(settings.open(&error));
    DirectoryLoader loader;
    WorkspaceController workspace(&loader, nullptr, nullptr, nullptr, initial);
    QVERIFY(waitPaneLoaded(workspace.pane(0), dirA));
    QVERIFY(waitPaneLoaded(workspace.pane(1), dirB));

    LayoutController controller(&workspace, &settings);
    QSignalSpy spy(&controller, &LayoutController::layoutsChanged);
    QVERIFY(controller.names().isEmpty());

    QVERIFY(controller.saveCurrent(QStringLiteral("工作区 A"), false, &error));
    QCOMPARE(spy.count(), 1);
    QCOMPARE(controller.names(), QStringList{QStringLiteral("工作区 A")});
    QVERIFY(controller.contains(QStringLiteral("  工作区 A  ")));
    QVERIFY(!controller.contains(QStringLiteral("不存在")));
    const LayoutConfig savedA = controller.layoutFor(QStringLiteral("工作区 A"));
    QVERIFY(savedA.hasPaneLayout());
    QVERIFY(savedA.dualPane);
    QVERIFY(!savedA.previewVisible);
    QVERIFY(savedA.splitterSizes == (QList<int>{600, 600}));

    // 同名需 replace=true 才覆盖。
    error.clear();
    QVERIFY(!controller.saveCurrent(QStringLiteral("工作区 A"), false, &error));
    QVERIFY(error.contains(QStringLiteral("已存在同名布局")));
    QCOMPARE(spy.count(), 1);

    workspace.setDualPane(false);
    workspace.setPreviewVisible(true);
    QVERIFY(controller.saveCurrent(QStringLiteral("工作区 A"), true, &error));
    QCOMPARE(spy.count(), 2);
    QVERIFY(!controller.layoutFor(QStringLiteral("工作区 A")).dualPane);
    QVERIFY(controller.layoutFor(QStringLiteral("工作区 A")).previewVisible);

    QVERIFY(controller.saveCurrent(QStringLiteral("每日"), false, &error));
    QCOMPARE(controller.names().size(), 2);
    QVERIFY(controller.names().contains(QStringLiteral("每日")));

    // 重命名：不存在/冲突报错，合法名称去空白生效。
    error.clear();
    QVERIFY(!controller.rename(QStringLiteral("不存在"), QStringLiteral("X"), &error));
    QVERIFY(error.contains(QStringLiteral("布局不存在")));
    error.clear();
    QVERIFY(!controller.rename(QStringLiteral("每日"), QStringLiteral("工作区 A"), &error));
    QVERIFY(error.contains(QStringLiteral("已存在同名布局")));
    QVERIFY(controller.rename(QStringLiteral("  每日 "), QStringLiteral("  常用  "), &error));
    QVERIFY(controller.names().contains(QStringLiteral("常用")));
    QVERIFY(!controller.contains(QStringLiteral("每日")));

    // 切换布局：恢复双栏/预览等状态。
    workspace.setDualPane(true);
    workspace.setPreviewVisible(false);
    QVERIFY(controller.apply(QStringLiteral("工作区 A"), &error));
    QVERIFY(!workspace.dualPane());
    QVERIFY(workspace.previewVisible());
    QVERIFY(waitPaneLoaded(workspace.pane(0), dirA));
    error.clear();
    QVERIFY(!controller.apply(QStringLiteral("missing"), &error));
    QVERIFY(error.contains(QStringLiteral("布局不存在")));

    // 跨重启保留：新设置存储与新控制器载入后名称与布局一致。
    SettingsStore settings2(configDir);
    QVERIFY(settings2.open(&error));
    LayoutConfig initial2 = initial;
    initial2.previewVisible = false;
    WorkspaceController workspace2(&loader, nullptr, nullptr, nullptr, initial2);
    LayoutController controller2(&workspace2, &settings2);
    QSignalSpy spy2(&controller2, &LayoutController::layoutsChanged);
    controller2.load();
    QVERIFY(spy2.count() >= 1);
    QCOMPARE(controller2.names().size(), 2);
    QVERIFY(controller2.names().contains(QStringLiteral("工作区 A")));
    QVERIFY(controller2.names().contains(QStringLiteral("常用")));
    QVERIFY(!controller2.layoutFor(QStringLiteral("工作区 A")).dualPane);
    QVERIFY(controller2.layoutFor(QStringLiteral("工作区 A")).previewVisible);
    QVERIFY(controller2.layoutFor(QStringLiteral("常用")).hasPaneLayout());
    // 重复 load 内容一致不再发信号。
    const int spyCountBefore = spy2.count();
    controller2.load();
    QCOMPARE(spy2.count(), spyCountBefore);

    QVERIFY(controller2.apply(QStringLiteral("工作区 A"), &error));
    QVERIFY(!workspace2.dualPane());
    QVERIFY(workspace2.previewVisible());
    QVERIFY(waitPaneLoaded(workspace2.pane(0), dirA));

    // 损坏项（非对象、空布局、非法名称）载入时忽略。
    QJsonObject layouts;
    layouts.insert(QStringLiteral("坏项"), QStringLiteral("not-object"));
    layouts.insert(QStringLiteral("空布局"), QJsonObject());
    layouts.insert(QStringLiteral("   "), controller2.layoutFor(QStringLiteral("工作区 A")).toJson());
    layouts.insert(QStringLiteral("正常"), controller2.layoutFor(QStringLiteral("工作区 A")).toJson());
    settings2.setValue(QStringLiteral("layouts"), layouts);
    QVERIFY(settings2.save(&error));
    LayoutController controller3(&workspace2, &settings2);
    controller3.load();
    QCOMPARE(controller3.names(), QStringList{QStringLiteral("正常")});
}

void TestLayout::layoutControllerValidationAndRollback()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    const QString dirA = temp.path() + QStringLiteral("/A");
    QVERIFY(QDir().mkpath(dirA));

    SettingsStore settings(temp.path() + QStringLiteral("/cfg"));
    QString error;
    QVERIFY(settings.open(&error));
    LayoutConfig initial;
    initial.panes[0].tabs = QList<TabState>{makeTab(dirA)};
    initial.panes[1].tabs = QList<TabState>{makeTab(dirA)};

    DirectoryLoader loader;
    WorkspaceController workspace(&loader, nullptr, nullptr, nullptr, initial);
    QVERIFY(waitPaneLoaded(workspace.pane(0), dirA));

    QVERIFY(LayoutController::normalizeName(QStringLiteral("  ")).isEmpty());
    QVERIFY(LayoutController::normalizeName(QString(65, QLatin1Char('a'))).isEmpty());
    QVERIFY(!LayoutController::normalizeName(QString(64, QLatin1Char('a'))).isEmpty());
    QVERIFY(LayoutController::normalizeName(QStringLiteral("a\tb")).isEmpty());

    LayoutController controller(&workspace, &settings);
    QVERIFY(!controller.saveCurrent(QStringLiteral("   "), false, &error));
    QVERIFY(!error.isEmpty());
    error.clear();
    QVERIFY(!controller.saveCurrent(QString(65, QLatin1Char('a')), false, &error));
    QVERIFY(!error.isEmpty());
    error.clear();
    QVERIFY(!controller.save(QStringLiteral("空"), LayoutConfig(), false, &error));
    QVERIFY(error.contains(QStringLiteral("标签")));
    QVERIFY(controller.names().isEmpty());

    QVERIFY(controller.saveCurrent(QStringLiteral("原布局"), false, &error));
    QVERIFY(controller.remove(QStringLiteral("原布局"), &error));
    QVERIFY(controller.names().isEmpty());
    error.clear();
    QVERIFY(!controller.remove(QStringLiteral("原布局"), &error));
    QVERIFY(!error.isEmpty());

    // 写盘失败（配置路径被目录占住）：名称、内存与设置根对象均回滚。
    QVERIFY(controller.saveCurrent(QStringLiteral("保留"), false, &error));
    const QStringList namesBefore = controller.names();
    const QJsonObject layoutsBefore = settings.value(QStringLiteral("layouts")).toObject();
    QVERIFY(QFile::remove(settings.filePath()));
    QVERIFY(QDir().mkpath(settings.filePath()));
    error.clear();
    QVERIFY(!controller.saveCurrent(QStringLiteral("新布局"), false, &error));
    QVERIFY(!error.isEmpty());
    QCOMPARE(controller.names(), namesBefore);
    QCOMPARE(settings.value(QStringLiteral("layouts")).toObject(), layoutsBefore);
    QVERIFY(!controller.rename(QStringLiteral("保留"), QStringLiteral("改名"), &error));
    QCOMPARE(controller.names(), namesBefore);
    QVERIFY(!controller.remove(QStringLiteral("保留"), &error));
    QCOMPARE(controller.names(), namesBefore);

    LayoutController noWorkspace(nullptr, &settings);
    QVERIFY(!noWorkspace.saveCurrent(QStringLiteral("X"), false, &error));
    QVERIFY(!noWorkspace.apply(QStringLiteral("X"), &error));
}

QTEST_GUILESS_MAIN(TestLayout)
#include "test_layout.moc"
