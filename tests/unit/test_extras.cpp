#include "commands/LanchatSendController.h"
#include "domain/TabState.h"
#include "domain/TextDiff.h"
#include "services/diff/TextDiff.h"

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

QTEST_GUILESS_MAIN(TestExtras)
#include "test_extras.moc"
