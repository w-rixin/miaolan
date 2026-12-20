#include "commands/LanchatSendController.h"
#include "commands/TextEditController.h"
#include "domain/FileEntry.h"
#include "domain/FileMetadata.h"
#include "domain/TabState.h"
#include "domain/TextDiff.h"
#include "services/browse/FileViewOrder.h"
#include "services/diff/TextDiff.h"
#include "ui/fileview/FileListModel.h"

#include <QDir>
#include <QFile>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QtTest>

using namespace miaolan;

class TestExtras : public QObject
{
    Q_OBJECT

private slots:
    void diffLinesBasic();
    void diffStatsCounts();
    void tabStateColumnOrderRoundTrip();
    void tabStateColumnOrderInvalid();
    void readTextLinesUtf8AndBinary();
    void lanchatSendRejectsEmptySelection();
    void tabStateMetadataFilterRoundTrip();
    void textEditReadWriteAndBinary();
    void buildViewOrderMetadataFilter();
    void expansionCollapseRemovesChildRows();
};

void TestExtras::diffLinesBasic()
{
    const QStringList left = QStringList() << QStringLiteral("a") << QStringLiteral("b")
                                           << QStringLiteral("c");
    const QStringList right = QStringList() << QStringLiteral("a") << QStringLiteral("x")
                                            << QStringLiteral("c");
    const QVector<domain::DiffLine> lines = domain::diffLines(left, right);
    QCOMPARE(lines.size(), 4);
    QCOMPARE(lines.at(0).kind, domain::DiffKind::Equal);
    QCOMPARE(lines.at(0).text, QStringLiteral("a"));
    QCOMPARE(lines.at(1).kind, domain::DiffKind::LeftOnly);
    QCOMPARE(lines.at(1).text, QStringLiteral("b"));
    QCOMPARE(lines.at(2).kind, domain::DiffKind::RightOnly);
    QCOMPARE(lines.at(2).text, QStringLiteral("x"));
    QCOMPARE(lines.at(3).kind, domain::DiffKind::Equal);
    QCOMPARE(lines.at(3).text, QStringLiteral("c"));
    QCOMPARE(lines.at(1).leftNumber, 2);
    QCOMPARE(lines.at(1).rightNumber, 0);
    QCOMPARE(lines.at(2).leftNumber, 0);
    QCOMPARE(lines.at(2).rightNumber, 2);
}

void TestExtras::diffStatsCounts()
{
    const QStringList left = QStringList() << QStringLiteral("a") << QStringLiteral("b");
    const QStringList right = QStringList() << QStringLiteral("a") << QStringLiteral("c");
    const QVector<domain::DiffLine> lines = domain::diffLines(left, right);
    const domain::DiffStats stats = domain::diffStats(lines);
    QCOMPARE(stats.equal, 1);
    QCOMPARE(stats.leftOnly, 1);
    QCOMPARE(stats.rightOnly, 1);
}

void TestExtras::tabStateColumnOrderRoundTrip()
{
    domain::TabState state;
    state.columnOrder = QVector<int>() << 2 << 0 << 3 << 1;
    const QJsonObject object = state.toJson();
    const domain::TabState restored = domain::TabState::fromJson(object);
    QCOMPARE(restored.columnOrder.size(), domain::kColumnCount);
    QCOMPARE(restored.columnOrder.at(0), 2);
    QCOMPARE(restored.columnOrder.at(1), 0);
    QCOMPARE(restored.columnOrder.at(2), 3);
    QCOMPARE(restored.columnOrder.at(3), 1);
}

void TestExtras::tabStateColumnOrderInvalid()
{
    domain::TabState state;
    state.columnOrder = QVector<int>() << 0 << 0 << 1 << 2;
    const domain::TabState restored = domain::TabState::fromJson(state.toJson());
    QCOMPARE(restored.columnOrder.size(), domain::kColumnCount);
    for (int i = 0; i < domain::kColumnCount; ++i) {
        QCOMPARE(restored.columnOrder.at(i), i);
    }
}

void TestExtras::readTextLinesUtf8AndBinary()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString utf8Path = dir.path() + QStringLiteral("/utf8.txt");
    QFile utf8File(utf8Path);
    QVERIFY(utf8File.open(QIODevice::WriteOnly));
    utf8File.write("hello\nworld\n");
    utf8File.close();

    QStringList lines;
    QString error;
    QVERIFY(services::readTextLines(utf8Path, &lines, &error));
    QCOMPARE(lines.size(), 3);
    QCOMPARE(lines.at(0), QStringLiteral("hello"));
    QCOMPARE(lines.at(1), QStringLiteral("world"));

    const QString binaryPath = dir.path() + QStringLiteral("/binary.bin");
    QFile binaryFile(binaryPath);
    QVERIFY(binaryFile.open(QIODevice::WriteOnly));
    binaryFile.write(QByteArray("a\0b", 3));
    binaryFile.close();
    QVERIFY(!services::readTextLines(binaryPath, &lines, &error));
    QVERIFY(!error.isEmpty());
}

void TestExtras::lanchatSendRejectsEmptySelection()
{
    commands::LanchatSendController controller;
    QString error;
    QVERIFY(!controller.sendPaths(QStringList(), &error));
    QVERIFY(!error.isEmpty());
}

void TestExtras::tabStateMetadataFilterRoundTrip()
{
    domain::TabState state;
    state.starOnly = true;
    state.colorFilter = QStringLiteral("blue");
    state.tagFilter = QStringLiteral("重要");
    const domain::TabState restored = domain::TabState::fromJson(state.toJson());
    QVERIFY(restored.starOnly);
    QCOMPARE(restored.colorFilter, QStringLiteral("blue"));
    QCOMPARE(restored.tagFilter, QStringLiteral("重要"));
}

void TestExtras::textEditReadWriteAndBinary()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.path() + QStringLiteral("/note.txt");
    QVERIFY(commands::TextEditController::isEditableText(path) == false); // 文件尚不存在

    QString error;
    QVERIFY(commands::TextEditController::write(path, QStringLiteral("你好 hello"), false, &error));
    QString text;
    bool hadBom = false;
    QVERIFY(commands::TextEditController::read(path, &text, &hadBom, &error));
    QCOMPARE(text, QStringLiteral("你好 hello"));
    QVERIFY(!hadBom);
    QVERIFY(commands::TextEditController::isEditableText(path));

    const QString binaryPath = dir.path() + QStringLiteral("/data.bin");
    QFile binary(binaryPath);
    QVERIFY(binary.open(QIODevice::WriteOnly));
    binary.write(QByteArray("a\0b", 3));
    binary.close();
    QVERIFY(!commands::TextEditController::read(binaryPath, &text, &hadBom, &error));
    QVERIFY(!error.isEmpty());
}

void TestExtras::buildViewOrderMetadataFilter()
{
    QList<domain::FileEntry> entries;
    domain::FileEntry a;
    a.name = QStringLiteral("a.txt");
    domain::FileEntry b;
    b.name = QStringLiteral("b.txt");
    entries << a << b;

    domain::TabState state;
    state.starOnly = true;
    QHash<QString, domain::FileMetadata> metadata;
    domain::FileMetadata meta;
    meta.absPath = QStringLiteral("/tmp/b.txt");
    meta.rating = 3;
    metadata.insert(meta.absPath, meta);

    const domain::ViewOrder order =
        services::buildViewOrder(entries, state, metadata, QStringLiteral("/tmp"));
    QVERIFY(order.order.size() >= 1);
    // 只有带星标的 b.txt 命中（下标 1）。
    QCOMPARE(order.order, QVector<int>() << 1);

    // 无筛选条件时行为与两参数版本一致：两项全在。
    domain::TabState plain;
    const domain::ViewOrder all = services::buildViewOrder(entries, plain, metadata, QStringLiteral("/tmp"));
    QCOMPARE(all.order.size(), 2);
}

void TestExtras::expansionCollapseRemovesChildRows()
{
    domain::FileEntry folder;
    folder.name = QStringLiteral("docs");
    folder.isDir = true;
    domain::FileEntry file;
    file.name = QStringLiteral("a.txt");
    file.isDir = false;

    const QList<domain::FileEntry> entries = QList<domain::FileEntry>() << folder;
    domain::ViewOrder order;
    order.order = QVector<int>() << 0;

    ui::FileListModel model;
    model.setDirectoryPath(QStringLiteral("/tmp"));
    model.setContent(entries, order, false);

    QHash<QString, QList<domain::FileEntry>> children;
    children.insert(QStringLiteral("/tmp/docs"), QList<domain::FileEntry>() << file);
    QSet<QString> expanded;
    expanded.insert(QStringLiteral("/tmp/docs"));

    // 展开：顶层 1 行 + 子项 1 行。
    model.setExpansion(children, expanded);
    QCOMPARE(model.rowCount(), 2);
    QCOMPARE(model.data(model.index(0, 0), ui::FileListModel::ExpandStateRole).toInt(), 2);

    // 折叠：m_children 缓存仍在，但子行必须随 m_expanded 移除而消失。
    expanded.clear();
    model.setExpansion(children, expanded);
    QCOMPARE(model.rowCount(), 1);
    QCOMPARE(model.data(model.index(0, 0), ui::FileListModel::ExpandStateRole).toInt(), 1);

    // 再次展开仍可恢复。
    expanded.insert(QStringLiteral("/tmp/docs"));
    model.setExpansion(children, expanded);
    QCOMPARE(model.rowCount(), 2);
}

QTEST_GUILESS_MAIN(TestExtras)
#include "test_extras.moc"
