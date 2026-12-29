#include "domain/FileEntry.h"
#include "domain/FileTypes.h"
#include "domain/LayoutConfig.h"
#include "domain/NavigationHistory.h"
#include "domain/PaneState.h"
#include "domain/SearchModels.h"
#include "domain/TabState.h"
#include "infra/FormatUtils.h"
#include "infra/NameFilter.h"
#include "infra/WildcardMatcher.h"
#include "services/browse/FileViewOrder.h"
#include "services/browse/MountScanner.h"

#include <QJsonObject>
#include <QtTest>

using namespace miaolan;
using namespace miaolan::domain;
using namespace miaolan::services;

namespace {

FileEntry makeEntry(const QString &name, bool isDir, qint64 size, qint64 modifiedSecs)
{
    FileEntry entry;
    entry.name = name;
    entry.isDir = isDir;
    entry.isHidden = name.startsWith(QLatin1Char('.'));
    entry.size = isDir ? 0 : size;
    entry.modifiedSecs = modifiedSecs;
    return entry;
}

QList<FileEntry> sampleEntries()
{
    return QList<FileEntry>{
        makeEntry(QStringLiteral("docs"), true, 0, 100),
        makeEntry(QStringLiteral("b.txt"), false, 20, 200),
        makeEntry(QStringLiteral("a.PNG"), false, 300, 150),
        makeEntry(QStringLiteral(".hidden"), false, 5, 50),
        makeEntry(QStringLiteral("c.zip"), false, 10, 300),
    };
}

} // namespace

class TestBrowse : public QObject
{
    Q_OBJECT

private slots:
    void historyNavigation();
    void historyForwardClearedByNewNavigation();
    void wildcardMatcher();
    void nameFilter();
    void formatByteSize();
    void fileTypes();
    void sortByName();
    void sortBySizeModifiedType();
    void hiddenAndQuickFilter();
    void typeFilter();
    void groupByKind();
    void stateSerialization();
    void columnsViewModeSerialization();
    void emptyOrder();
    void networkUrlNormalization();
};

void TestBrowse::historyNavigation()
{
    TabState tab;
    tab.path = QStringLiteral("/home/demo");
    QVERIFY(NavigationHistory::record(tab, QStringLiteral("/home/demo/docs")));
    QCOMPARE(tab.path, QStringLiteral("/home/demo/docs"));
    QVERIFY(NavigationHistory::canGoBack(tab));
    QVERIFY(!NavigationHistory::canGoForward(tab));
    QVERIFY(!NavigationHistory::record(tab, QStringLiteral("/home/demo/docs")));

    QVERIFY(NavigationHistory::goBack(tab));
    QCOMPARE(tab.path, QStringLiteral("/home/demo"));
    QVERIFY(NavigationHistory::canGoForward(tab));
    QVERIFY(NavigationHistory::goForward(tab));
    QCOMPARE(tab.path, QStringLiteral("/home/demo/docs"));

    QVERIFY(NavigationHistory::goUp(tab));
    QCOMPARE(tab.path, QStringLiteral("/home/demo"));
    QVERIFY(NavigationHistory::goUp(tab));
    QCOMPARE(tab.path, QStringLiteral("/home"));

    TabState rootTab;
    rootTab.path = QStringLiteral("/");
    QVERIFY(!NavigationHistory::goUp(rootTab));
    QCOMPARE(NavigationHistory::parentPath(QStringLiteral("/")), QString());
    QCOMPARE(NavigationHistory::parentPath(QStringLiteral("/home")), QStringLiteral("/"));
    // 末尾斜杠与不带斜杠指向同一目录，上一级都应回到根
    QCOMPARE(NavigationHistory::parentPath(QStringLiteral("/home/")), QStringLiteral("/"));
    QCOMPARE(NavigationHistory::parentPath(QStringLiteral("/home/demo/")), QStringLiteral("/home"));
    QCOMPARE(NavigationHistory::parentPath(QStringLiteral("/tmp")), QStringLiteral("/"));
    QCOMPARE(NavigationHistory::parentPath(QStringLiteral("relative")), QStringLiteral("/"));

    TabState deep;
    deep.path = QStringLiteral("/start");
    for (int i = 0; i < 130; ++i) {
        NavigationHistory::record(deep, QStringLiteral("/p%1").arg(i));
    }
    QCOMPARE(deep.backStack.size(), NavigationHistory::kMaxDepth);
}

void TestBrowse::historyForwardClearedByNewNavigation()
{
    TabState tab;
    tab.path = QStringLiteral("/a");
    NavigationHistory::record(tab, QStringLiteral("/b"));
    NavigationHistory::record(tab, QStringLiteral("/c"));
    QVERIFY(NavigationHistory::goBack(tab));
    QVERIFY(NavigationHistory::canGoForward(tab));
    NavigationHistory::record(tab, QStringLiteral("/d"));
    QVERIFY(!NavigationHistory::canGoForward(tab));
    QCOMPARE(tab.path, QStringLiteral("/d"));
    QCOMPARE(tab.backStack.last(), QStringLiteral("/b"));
}

void TestBrowse::wildcardMatcher()
{
    QVERIFY(infra::wildcardMatch(QStringLiteral("Report.PDF"), QStringLiteral("*.pdf")));
    QVERIFY(infra::wildcardMatch(QStringLiteral("a.tar.gz"), QStringLiteral("a.*.gz")));
    QVERIFY(infra::wildcardMatch(QStringLiteral("x1"), QStringLiteral("x?")));
    QVERIFY(!infra::wildcardMatch(QStringLiteral("x12"), QStringLiteral("x?")));
    QVERIFY(!infra::wildcardMatch(QStringLiteral("report.pdf.bak"), QStringLiteral("*.pdf")));
    QVERIFY(infra::wildcardMatch(QStringLiteral("a.b"), QStringLiteral("a.b")));
    QVERIFY(infra::wildcardMatch(QStringLiteral("anything"), QString()));
}

void TestBrowse::nameFilter()
{
    QVERIFY(infra::matchesNameFilter(QStringLiteral("anything"), QString()));
    QVERIFY(infra::matchesNameFilter(QStringLiteral("QuarterReport.docx"),
                                     QStringLiteral("report")));
    QVERIFY(infra::matchesNameFilter(QStringLiteral("a.PNG"), QStringLiteral("*.png")));
    QVERIFY(infra::matchesNameFilter(QStringLiteral("b.txt"), QStringLiteral("/^b/")));
    QVERIFY(!infra::matchesNameFilter(QStringLiteral("ab.txt"), QStringLiteral("/^b/")));
    // 无效正则退化为子串匹配
    QVERIFY(infra::matchesNameFilter(QStringLiteral("a[b.txt"), QStringLiteral("/[b/")));
}

void TestBrowse::formatByteSize()
{
    QCOMPARE(infra::formatByteSize(0), QStringLiteral("0 B"));
    QCOMPARE(infra::formatByteSize(512), QStringLiteral("512 B"));
    QCOMPARE(infra::formatByteSize(1024), QStringLiteral("1.0 KB"));
    QCOMPARE(infra::formatByteSize(1536), QStringLiteral("1.5 KB"));
    QCOMPARE(infra::formatByteSize(1048576), QStringLiteral("1.0 MB"));
    QCOMPARE(infra::formatByteSize(-1), QString());
    QVERIFY(infra::formatModifiedTime(0).isEmpty());
    QVERIFY(!infra::formatModifiedTime(1700000000).isEmpty());
}

void TestBrowse::fileTypes()
{
    QCOMPARE(static_cast<int>(kindOf(makeEntry(QStringLiteral("dir"), true, 0, 0))), static_cast<int>(FileKind::Folder));
    QCOMPARE(static_cast<int>(kindOf(makeEntry(QStringLiteral("a.PNG"), false, 1, 0))), static_cast<int>(FileKind::Image));
    QCOMPARE(static_cast<int>(kindOf(makeEntry(QStringLiteral("a.tar.gz"), false, 1, 0))), static_cast<int>(FileKind::Archive));
    QCOMPARE(static_cast<int>(kindOf(makeEntry(QStringLiteral("README"), false, 1, 0))), static_cast<int>(FileKind::Other));
    QCOMPARE(typeDescription(makeEntry(QStringLiteral("dir"), true, 0, 0)),
             QStringLiteral("文件夹"));
    QCOMPARE(typeDescription(makeEntry(QStringLiteral("a.png"), false, 1, 0)),
             QStringLiteral("PNG 图片"));
    QCOMPARE(typeDescription(makeEntry(QStringLiteral("noext"), false, 1, 0)),
             QStringLiteral("文件"));
    QCOMPARE(typeDescription(makeEntry(QStringLiteral("x.xyz"), false, 1, 0)),
             QStringLiteral("XYZ 文件"));
}

void TestBrowse::sortByName()
{
    const QList<FileEntry> entries = sampleEntries();

    TabState state;
    ViewOrder view = buildViewOrder(entries, state);
    const QVector<int> nameAsc{0, 2, 1, 4};
    QVERIFY(view.order == nameAsc);
    QCOMPARE(view.groups.size(), 1);
    QVERIFY(view.groups.at(0).title.isEmpty());
    QCOMPARE(view.groups.at(0).end, 4);

    state.sortOrder = SortOrder::Descending;
    view = buildViewOrder(entries, state);
    const QVector<int> nameDesc{0, 4, 1, 2};
    QVERIFY(view.order == nameDesc);
}

void TestBrowse::sortBySizeModifiedType()
{
    const QList<FileEntry> entries = sampleEntries();
    TabState state;

    state.sortField = SortField::Size;
    const QVector<int> bySize{0, 4, 1, 2};
    QVERIFY(buildViewOrder(entries, state).order == bySize);

    state.sortField = SortField::Modified;
    state.sortOrder = SortOrder::Descending;
    const QVector<int> byModified{0, 4, 1, 2};
    QVERIFY(buildViewOrder(entries, state).order == byModified);

    state.sortField = SortField::Type;
    state.sortOrder = SortOrder::Ascending;
    const QVector<int> byType{0, 1, 2, 4};
    QVERIFY(buildViewOrder(entries, state).order == byType);
}

void TestBrowse::hiddenAndQuickFilter()
{
    const QList<FileEntry> entries = sampleEntries();
    TabState state;
    state.showHidden = true;
    const QVector<int> withHidden{0, 3, 2, 1, 4};
    QVERIFY(buildViewOrder(entries, state).order == withHidden);

    TabState filtered;
    filtered.quickFilter = QStringLiteral("*.png");
    const QVector<int> onlyPng{2};
    QVERIFY(buildViewOrder(entries, filtered).order == onlyPng);

    filtered.quickFilter = QStringLiteral("/^c/");
    const QVector<int> onlyC{4};
    QVERIFY(buildViewOrder(entries, filtered).order == onlyC);
}

void TestBrowse::typeFilter()
{
    const QList<FileEntry> entries = sampleEntries();
    // 条目：0 docs(目录)、1 b.txt、2 a.PNG、3 .hidden、4 c.zip（隐藏默认不显示）。

    TabState state;
    state.typeFilter = QStringLiteral("images");
    QVERIFY(buildViewOrder(entries, state).order == QVector<int>{2});

    // 选「文件夹」只留目录；选其他分类时目录被排除。
    state.typeFilter = QStringLiteral("folders");
    QVERIFY(buildViewOrder(entries, state).order == QVector<int>{0});

    state.typeFilter = QStringLiteral("documents");
    QVERIFY(buildViewOrder(entries, state).order == QVector<int>{1});

    state.typeFilter = QStringLiteral("archives");
    QVERIFY(buildViewOrder(entries, state).order == QVector<int>{4});

    state.typeFilter = QStringLiteral("others");
    QVERIFY(buildViewOrder(entries, state).order.isEmpty());

    // 显示隐藏文件后，「其他」包含 .hidden。
    state.showHidden = true;
    QVERIFY(buildViewOrder(entries, state).order == QVector<int>{3});

    // 与快速过滤名称模式叠加生效（交集）。
    state.showHidden = false;
    state.typeFilter = QStringLiteral("images");
    state.quickFilter = QStringLiteral("*.png");
    QVERIFY(buildViewOrder(entries, state).order == QVector<int>{2});
    state.quickFilter = QStringLiteral("*.txt");
    QVERIFY(buildViewOrder(entries, state).order.isEmpty());

    // 未知分类不参与过滤（等价全部类型），且不合法值在反序列化时被清空。
    state.quickFilter.clear();
    state.typeFilter = QStringLiteral("no-such-category");
    const QVector<int> allVisible{0, 2, 1, 4};
    QVERIFY(buildViewOrder(entries, state).order == allVisible);
    QVERIFY(isValidTypeCategory(QString()));
    QVERIFY(isValidTypeCategory(QStringLiteral("images")));
    QVERIFY(!isValidTypeCategory(QStringLiteral("no-such-category")));
    QCOMPARE(searchTypeCategories().size(), 8);

    QJsonObject bogus;
    bogus.insert(QStringLiteral("typeFilter"), QStringLiteral("bogus"));
    QCOMPARE(TabState::fromJson(bogus).typeFilter, QString());

    TabState persisted;
    persisted.typeFilter = QStringLiteral("images");
    QCOMPARE(TabState::fromJson(persisted.toJson()).typeFilter, QStringLiteral("images"));
}

void TestBrowse::groupByKind()
{
    const QList<FileEntry> entries = sampleEntries();
    TabState state;
    state.groupBy = GroupBy::Kind;
    const ViewOrder view = buildViewOrder(entries, state);

    const QVector<int> expectedOrder{0, 1, 2, 4};
    QVERIFY(view.order == expectedOrder);
    QCOMPARE(view.groups.size(), 4);
    QCOMPARE(view.groups.at(0).title, QStringLiteral("文件夹"));
    QCOMPARE(view.groups.at(0).begin, 0);
    QCOMPARE(view.groups.at(0).end, 1);
    QCOMPARE(view.groups.at(1).title, QStringLiteral("文档"));
    QCOMPARE(view.groups.at(2).title, QStringLiteral("图片"));
    QCOMPARE(view.groups.at(3).title, QStringLiteral("压缩包"));
    QVERIFY(view.hasGroupTitles());
}

void TestBrowse::stateSerialization()
{
    TabState tab;
    tab.path = QStringLiteral("/home/demo/文档");
    tab.viewMode = ViewMode::Icons;
    tab.sortField = SortField::Modified;
    tab.sortOrder = SortOrder::Descending;
    tab.groupBy = GroupBy::Kind;
    tab.showHidden = true;
    tab.quickFilter = QStringLiteral("*.pdf");
    tab.backStack = QStringList{QStringLiteral("/home/demo"), QStringLiteral("/tmp")};
    tab.forwardStack = QStringList{QStringLiteral("/")};
    tab.columnWidths = QVector<int>{310, 80, 120, 160};
    tab.hiddenColumns = QVector<int>{3};

    const TabState restored = TabState::fromJson(tab.toJson());
    QCOMPARE(restored.path, tab.path);
    QCOMPARE(static_cast<int>(restored.viewMode), static_cast<int>(ViewMode::Icons));
    QCOMPARE(static_cast<int>(restored.sortField), static_cast<int>(SortField::Modified));
    QCOMPARE(static_cast<int>(restored.sortOrder), static_cast<int>(SortOrder::Descending));
    QCOMPARE(static_cast<int>(restored.groupBy), static_cast<int>(GroupBy::Kind));
    QCOMPARE(restored.showHidden, true);
    QCOMPARE(restored.quickFilter, tab.quickFilter);
    QCOMPARE(restored.backStack, tab.backStack);
    QCOMPARE(restored.forwardStack, tab.forwardStack);
    QVERIFY(restored.columnWidths == tab.columnWidths);
    QVERIFY(restored.hiddenColumns == tab.hiddenColumns);

    PaneState pane;
    pane.tabs = QList<TabState>{tab, TabState::fromJson(QJsonObject())};
    pane.activeTab = 1;
    pane.treeVisible = true;
    const PaneState restoredPane = PaneState::fromJson(pane.toJson());
    QCOMPARE(restoredPane.tabs.size(), 2);
    QCOMPARE(restoredPane.activeTab, 1);
    QCOMPARE(restoredPane.treeVisible, true);

    LayoutConfig layout;
    layout.windowGeometry = QStringLiteral("AAAA");
    layout.splitterSizes = QList<int>{620, 580};
    layout.dualPane = false;
    layout.activePane = 0;
    layout.panes[0] = pane;
    layout.panes[1] = PaneState();
    const LayoutConfig restoredLayout = LayoutConfig::fromJson(layout.toJson());
    QCOMPARE(restoredLayout.windowGeometry, QStringLiteral("AAAA"));
    QCOMPARE(restoredLayout.dualPane, false);
    QVERIFY(restoredLayout.hasPaneLayout());
    QCOMPARE(restoredLayout.panes[0].tabs.size(), 2);
    QVERIFY(restoredLayout.splitterSizes == layout.splitterSizes);

    const LayoutConfig empty = LayoutConfig::fromJson(QJsonObject());
    QVERIFY(!empty.hasPaneLayout());
    QCOMPARE(empty.dualPane, true);

    QJsonObject bad;
    bad.insert(QStringLiteral("sortField"), 99);
    bad.insert(QStringLiteral("viewMode"), -3);
    const TabState clamped = TabState::fromJson(bad);
    QCOMPARE(static_cast<int>(clamped.sortField), static_cast<int>(SortField::Name));
    QCOMPARE(static_cast<int>(clamped.viewMode), static_cast<int>(ViewMode::Details));
}

void TestBrowse::columnsViewModeSerialization()
{
    TabState tab;
    tab.path = QStringLiteral("/home/demo");
    tab.viewMode = ViewMode::Columns;
    const TabState restored = TabState::fromJson(tab.toJson());
    QCOMPARE(static_cast<int>(restored.viewMode), 2);
    QCOMPARE(restored.viewMode, ViewMode::Columns);

    // 越界值（>2）应钳制回 Details，确保新增档位不影响合法性校验。
    QJsonObject tooLarge;
    tooLarge.insert(QStringLiteral("viewMode"), 7);
    QCOMPARE(TabState::fromJson(tooLarge).viewMode, ViewMode::Details);
}

void TestBrowse::emptyOrder()
{
    const QList<FileEntry> entries = sampleEntries();
    TabState state;
    state.quickFilter = QStringLiteral("no-such-file");
    ViewOrder view = buildViewOrder(entries, state);
    QVERIFY(view.order.isEmpty());
    QCOMPARE(view.groups.size(), 1);
    QCOMPARE(view.groups.at(0).begin, 0);
    QCOMPARE(view.groups.at(0).end, 0);

    state.groupBy = GroupBy::Kind;
    view = buildViewOrder(entries, state);
    QVERIFY(view.order.isEmpty());
    QVERIFY(view.groups.isEmpty());
}

void TestBrowse::networkUrlNormalization()
{
    QCOMPARE(MountScanner::normalizeNetworkUrl(QStringLiteral("smb://192.168.1.10/share")),
             QStringLiteral("smb://192.168.1.10/share"));
    QCOMPARE(MountScanner::normalizeNetworkUrl(QStringLiteral("\\\\192.168.1.10\\share")),
             QStringLiteral("smb://192.168.1.10/share"));
    QCOMPARE(MountScanner::normalizeNetworkUrl(QStringLiteral("//192.168.1.10/share")),
             QStringLiteral("smb://192.168.1.10/share"));
    QCOMPARE(MountScanner::normalizeNetworkUrl(QStringLiteral("192.168.1.10/share")),
             QStringLiteral("smb://192.168.1.10/share"));
    QCOMPARE(MountScanner::normalizeNetworkUrl(QStringLiteral("ftp://files.local/pub")),
             QStringLiteral("ftp://files.local/pub"));
    QVERIFY(MountScanner::normalizeNetworkUrl(QString()).isEmpty());
    QVERIFY(MountScanner::normalizeNetworkUrl(QStringLiteral("smb://")).isEmpty());
}

QTEST_GUILESS_MAIN(TestBrowse)
#include "test_browse.moc"
