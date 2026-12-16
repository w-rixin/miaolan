#include "commands/PaneController.h"
#include "commands/RemoteController.h"
#include "domain/NavigationHistory.h"
#include "domain/PaneState.h"
#include "domain/RemoteModels.h"
#include "infra/PathUtils.h"
#include "services/filesystem/DirectoryLoader.h"

#include <QDir>
#include <QTemporaryDir>
#include <QtTest>

using namespace miaolan;
using namespace miaolan::commands;
using namespace miaolan::domain;
using namespace miaolan::services;

class TestRemotePane : public QObject
{
    Q_OBJECT

private slots:
    void pseudoPaths();
    void historyAndPathUtils();
    void paneNavigatesRemote();
    void paneOpensRemoteInNewTab();
};

void TestRemotePane::pseudoPaths()
{
    QCOMPARE(makeRemoteTabPath(QStringLiteral("abc-123"), QStringLiteral("/home/user")),
             QStringLiteral("remote://abc-123/home/user"));
    QCOMPARE(makeRemoteTabPath(QStringLiteral("abc"), QStringLiteral("/")),
             QStringLiteral("remote://abc/"));
    QCOMPARE(makeRemoteTabPath(QStringLiteral("abc"), QStringLiteral("rel/")),
             QStringLiteral("remote://abc/rel"));
    QVERIFY(makeRemoteTabPath(QString(), QStringLiteral("/")).isEmpty());
    QVERIFY(makeRemoteTabPath(QStringLiteral("a/b"), QStringLiteral("/")).isEmpty());
    QVERIFY(makeRemoteTabPath(QStringLiteral("abc"), QStringLiteral("/a/../b")).isEmpty());

    QVERIFY(isRemoteTabPath(QStringLiteral("remote://abc/x")));
    QVERIFY(!isRemoteTabPath(QStringLiteral("/tmp/x")));
    QVERIFY(!isRemoteTabPath(QStringLiteral("archive:/tmp/a.zip!/x")));

    QString connectionId;
    QString remotePath;
    QVERIFY(parseRemoteTabPath(QStringLiteral("remote://abc/"), &connectionId, &remotePath));
    QCOMPARE(connectionId, QStringLiteral("abc"));
    QCOMPARE(remotePath, QStringLiteral("/"));

    QVERIFY(parseRemoteTabPath(QStringLiteral("remote://abc"), &connectionId, &remotePath));
    QCOMPARE(remotePath, QStringLiteral("/"));

    QVERIFY(parseRemoteTabPath(QStringLiteral("remote://abc/a//b/"), &connectionId, &remotePath));
    QCOMPARE(remotePath, QStringLiteral("/a/b"));

    QVERIFY(parseRemoteTabPath(QStringLiteral("remote://abc/a/b"), nullptr, nullptr));
    QVERIFY(!parseRemoteTabPath(QStringLiteral("remote:///a"), &connectionId, &remotePath));
    QVERIFY(!parseRemoteTabPath(QStringLiteral("remote://abc/../x"), &connectionId, &remotePath));
    QVERIFY(!parseRemoteTabPath(QStringLiteral("/tmp/a"), &connectionId, &remotePath));
}

void TestRemotePane::historyAndPathUtils()
{
    QCOMPARE(NavigationHistory::parentPath(QStringLiteral("remote://abc/a/b")),
             makeRemoteTabPath(QStringLiteral("abc"), QStringLiteral("/a")));
    QCOMPARE(NavigationHistory::parentPath(QStringLiteral("remote://abc/a")),
             makeRemoteTabPath(QStringLiteral("abc"), QStringLiteral("/")));
    QVERIFY(NavigationHistory::parentPath(QStringLiteral("remote://abc/")).isEmpty());

    QCOMPARE(path::clean(QStringLiteral("remote://abc/a//b/")),
             QStringLiteral("remote://abc/a/b"));
    QCOMPARE(path::child(QStringLiteral("remote://abc/a"), QStringLiteral("x")),
             QStringLiteral("remote://abc/a/x"));
    QCOMPARE(path::child(QStringLiteral("remote://abc/"), QStringLiteral("x")),
             QStringLiteral("remote://abc/x"));
    QCOMPARE(path::displayName(QStringLiteral("remote://abc/a/b")), QStringLiteral("b"));
    QCOMPARE(path::displayName(QStringLiteral("remote://abc/")), QStringLiteral("abc"));
}

void TestRemotePane::paneNavigatesRemote()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    DirectoryLoader loader;
    RemoteController remote(nullptr);
    PaneState initial;
    initial.tabs.append(TabState());
    initial.activeTab = 0;
    PaneController pane(&loader, &remote, initial, nullptr);
    QVERIFY(!pane.isRemoteTab());

    pane.openRemote(QStringLiteral("missing-conn"), QStringLiteral("/"));
    QVERIFY(pane.isRemoteTab());
    QCOMPARE(pane.currentTab().path, QStringLiteral("remote://missing-conn/"));
    QCOMPARE(pane.remoteConnectionId(), QStringLiteral("missing-conn"));
    QCOMPARE(pane.remoteCurrentPath(), QStringLiteral("/"));
    QTRY_VERIFY_WITH_TIMEOUT(!pane.isLoading(), 5000);
    QVERIFY(pane.entries().isEmpty());
    QVERIFY(pane.loadError().contains(QStringLiteral("未找到远程连接")));
    QVERIFY(!pane.canGoUp());

    pane.openRemote(QStringLiteral("missing-conn"), QStringLiteral("/dir/sub"));
    QCOMPARE(pane.currentTab().path, QStringLiteral("remote://missing-conn/dir/sub"));
    QTRY_VERIFY_WITH_TIMEOUT(!pane.isLoading(), 5000);
    QVERIFY(pane.canGoUp());

    QVERIFY(pane.goUp());
    QCOMPARE(pane.currentTab().path, QStringLiteral("remote://missing-conn/dir"));
    QTRY_VERIFY_WITH_TIMEOUT(!pane.isLoading(), 5000);

    // 远程面板中输入相对路径：相对当前远程目录解析。
    pane.openPath(QStringLiteral("sub2"));
    QCOMPARE(pane.currentTab().path, QStringLiteral("remote://missing-conn/dir/sub2"));
    QTRY_VERIFY_WITH_TIMEOUT(!pane.isLoading(), 5000);

    // 无效的相对输入（含 ..）被忽略，标签保持不变。
    pane.openPath(QStringLiteral("../.."));
    QCOMPARE(pane.currentTab().path, QStringLiteral("remote://missing-conn/dir/sub2"));

    QVERIFY(pane.goBack());
    QCOMPARE(pane.currentTab().path, QStringLiteral("remote://missing-conn/dir"));
    QTRY_VERIFY_WITH_TIMEOUT(!pane.isLoading(), 5000);

    // 切回本地目录后恢复本地加载并清除远程状态。
    pane.openPath(temp.path());
    QVERIFY(!pane.isRemoteTab());
    QCOMPARE(pane.currentTab().path, path::clean(temp.path()));
    QTRY_VERIFY_WITH_TIMEOUT(!pane.isLoading(), 5000);
    QVERIFY(pane.loadError().isEmpty());
    QCOMPARE(pane.remoteConnectionId(), QString());
    QCOMPARE(pane.remoteCurrentPath(), QString());
}

void TestRemotePane::paneOpensRemoteInNewTab()
{
    DirectoryLoader loader;
    RemoteController remote(nullptr);
    PaneState initial;
    initial.tabs.append(TabState());
    initial.activeTab = 0;
    PaneController pane(&loader, &remote, initial, nullptr);

    pane.openRemoteInNewTab(QStringLiteral("missing-conn"), QStringLiteral("/pub"));
    QCOMPARE(pane.state().tabs.size(), 2);
    QCOMPARE(pane.state().activeTab, 1);
    QCOMPARE(pane.currentTab().path, QStringLiteral("remote://missing-conn/pub"));
    QTRY_VERIFY_WITH_TIMEOUT(!pane.isLoading(), 5000);
    QVERIFY(pane.loadError().contains(QStringLiteral("未找到远程连接")));

    // 切回本地标签：不残留远程状态。
    pane.activateTab(0);
    QVERIFY(!pane.isRemoteTab());
}

QTEST_GUILESS_MAIN(TestRemotePane)
#include "test_remotepane.moc"
