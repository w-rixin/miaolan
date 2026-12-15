#include "domain/Result.h"
#include "infra/PathUtils.h"
#include "miaolan_version.h"

#include <QString>
#include <QtTest>

using namespace miaolan;

class TestInfra : public QObject
{
    Q_OBJECT

private slots:
    void cleanPath();
    void abbreviateHome();
    void expandHome();
    void resultSuccessAndFailure();
    void versionIsNotEmpty();
};

void TestInfra::cleanPath()
{
    QCOMPARE(path::clean(QStringLiteral("/home/demo/")), QStringLiteral("/home/demo"));
    QCOMPARE(path::clean(QStringLiteral("/home/demo/../docs/")), QStringLiteral("/home/docs"));
    QCOMPARE(path::clean(QStringLiteral("/")), QStringLiteral("/"));
    QCOMPARE(path::clean(QString()), QString());
}

void TestInfra::abbreviateHome()
{
    const QString home = QStringLiteral("/home/demo");
    QCOMPARE(path::abbreviateHome(QStringLiteral("/home/demo"), home), QStringLiteral("~"));
    QCOMPARE(path::abbreviateHome(QStringLiteral("/home/demo/文档"), home),
             QStringLiteral("~/文档"));
    QCOMPARE(path::abbreviateHome(QStringLiteral("/home/demox"), home),
             QStringLiteral("/home/demox"));
    QCOMPARE(path::abbreviateHome(QStringLiteral("/tmp"), home), QStringLiteral("/tmp"));
}

void TestInfra::expandHome()
{
    const QString home = QStringLiteral("/home/demo");
    QCOMPARE(path::expandHome(QStringLiteral("~"), home), home);
    QCOMPARE(path::expandHome(QStringLiteral("~/文档/"), home), QStringLiteral("/home/demo/文档"));
    QCOMPARE(path::expandHome(QStringLiteral("/tmp/"), home), QStringLiteral("/tmp"));
}

void TestInfra::resultSuccessAndFailure()
{
    Result<int> ok = Result<int>::success(7);
    QVERIFY(ok.isOk());
    QVERIFY(static_cast<bool>(ok));
    QCOMPARE(ok.value(), 7);

    const Result<int> failed =
        Result<int>::failure(Error{QStringLiteral("失败"), QStringLiteral("tech-detail")});
    QVERIFY(!failed.isOk());
    QCOMPARE(failed.error().message, QStringLiteral("失败"));
}

void TestInfra::versionIsNotEmpty()
{
    QVERIFY(QStringLiteral(MIAOLAN_VERSION).size() > 0);
}

QTEST_GUILESS_MAIN(TestInfra)
#include "test_infra.moc"
