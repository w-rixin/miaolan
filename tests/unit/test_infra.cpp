#include "domain/Result.h"
#include "infra/Checksum.h"
#include "infra/NameFilter.h"
#include "infra/PathUtils.h"
#include "miaolan_version.h"

#include <QFile>
#include <QString>
#include <QTemporaryDir>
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
    void nameFilterMultipleWords();
    void checksumValues();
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

void TestInfra::nameFilterMultipleWords()
{
    using infra::matchesNameFilter;
    // 单条件保持历史行为：子串、通配符、正则。
    QVERIFY(matchesNameFilter(QStringLiteral("报告-2026.docx"), QStringLiteral("报告")));
    QVERIFY(matchesNameFilter(QStringLiteral("报告-2026.docx"), QStringLiteral("*.docx")));
    QVERIFY(matchesNameFilter(QStringLiteral("abc123.txt"), QStringLiteral("/^abc\\d+/")));
    // 多词为“与”关系，顺序无关。
    QVERIFY(matchesNameFilter(QStringLiteral("项目 周报 2026.docx"),
                              QStringLiteral("周报 2026")));
    QVERIFY(matchesNameFilter(QStringLiteral("项目 周报 2026.docx"),
                              QStringLiteral("2026 项目")));
    QVERIFY(!matchesNameFilter(QStringLiteral("项目 周报 2025.docx"),
                               QStringLiteral("周报 2026")));
    // 引号内的空白保留为整体。
    QVERIFY(matchesNameFilter(QStringLiteral("我的 文档.txt"),
                              QStringLiteral("\"我的 文档\" txt")));
}

void TestInfra::checksumValues()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString file = dir.path() + QStringLiteral("/data.bin");
    QFile out(file);
    QVERIFY(out.open(QIODevice::WriteOnly));
    QCOMPARE(out.write(QByteArray("abc")), qint64(3));
    out.close();

    infra::ChecksumValues values;
    QString error;
    QVERIFY(infra::computeChecksums(file, &values, &error));
    // 已知向量的 SHA1/MD5/SHA256（字符串 "abc"）。
    QCOMPARE(values.md5, QStringLiteral("900150983cd24fb0d6963f7d28e17f72"));
    QCOMPARE(values.sha1, QStringLiteral("a9993e364706816aba3e25717850c26c9cd0d89d"));
    QCOMPARE(values.sha256,
             QStringLiteral("ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"));

    // 校验 Sidecar 比对：写入 .sha256 后应报告匹配。
    QFile side(dir.path() + QStringLiteral("/data.sha256"));
    QVERIFY(side.open(QIODevice::WriteOnly | QIODevice::Text));
    side.write((values.sha256 + QStringLiteral("  data.bin\n")).toUtf8());
    side.close();
    const QVector<infra::SidecarCheck> checks = infra::checkSidecars(file, values);
    bool found = false;
    for (const infra::SidecarCheck &check : checks) {
        if (check.kind == infra::ChecksumKind::Sha256) {
            found = true;
            QVERIFY(check.matched);
        }
    }
    QVERIFY(found);
}

void TestInfra::versionIsNotEmpty()
{
    QVERIFY(QStringLiteral(MIAOLAN_VERSION).size() > 0);
}

QTEST_GUILESS_MAIN(TestInfra)
#include "test_infra.moc"
