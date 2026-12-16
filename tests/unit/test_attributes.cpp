#include "commands/FileActions.h"
#include "domain/AttributeChanges.h"
#include "services/filesystem/AttributeEditor.h"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QtTest>

#include <sys/stat.h>
#include <unistd.h>

using namespace miaolan;
using namespace miaolan::domain;
using namespace miaolan::services;

namespace {

AttributeChanges modeOnly(quint32 mode)
{
    AttributeChanges changes;
    changes.changeMode = true;
    changes.mode = mode;
    return changes;
}

bool writeText(const QString &path, const QByteArray &data)
{
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        return false;
    }
    return file.write(data) == data.size();
}

quint32 modeOf(const QString &path)
{
    struct stat status {};
    if (::lstat(QFile::encodeName(path).constData(), &status) != 0) {
        return 0xffffffffu;
    }
    return static_cast<quint32>(status.st_mode & 07777);
}

} // namespace

class TestAttributes : public QObject
{
    Q_OBJECT

private slots:
    void normalizeRules();
    void editorAppliesChanges();
    void editorFailures();
    void fileActionsRejectsArchive();
};

void TestAttributes::normalizeRules()
{
    QString error;
    AttributeChanges normalized;
    QVERIFY(!normalizeAttributeChanges(AttributeChanges(), &normalized, &error));
    QVERIFY(error.contains(QStringLiteral("至少")));
    QVERIFY(!normalizeAttributeChanges(AttributeChanges(), nullptr, &error));

    AttributeChanges bad = modeOnly(0100644u);
    error.clear();
    QVERIFY(!normalizeAttributeChanges(bad, &normalized, &error));
    QVERIFY(error.contains(QStringLiteral("权限位")));

    AttributeChanges valid = modeOnly(0755);
    valid.changeOwner = true;
    valid.owner = QStringLiteral("  root ");
    valid.changeGroup = true;
    valid.group = QStringLiteral(" users ");
    valid.changeModified = true;
    valid.modifiedSecs = 1700000000;
    error = QStringLiteral("stale");
    QVERIFY2(normalizeAttributeChanges(valid, &normalized, &error), qPrintable(error));
    QVERIFY(error.isEmpty());
    QVERIFY(normalized.changeMode);
    QCOMPARE(normalized.mode, 0755u);
    QVERIFY(normalized.changeOwner);
    QCOMPARE(normalized.owner, QStringLiteral("root"));
    QVERIFY(normalized.changeGroup);
    QCOMPARE(normalized.group, QStringLiteral("users"));
    QVERIFY(normalized.changeModified);
    QCOMPARE(normalized.modifiedSecs, qint64(1700000000));

    AttributeChanges missingOwner;
    missingOwner.changeOwner = true;
    missingOwner.owner = QStringLiteral("   ");
    error.clear();
    QVERIFY(!normalizeAttributeChanges(missingOwner, &normalized, &error));
    QVERIFY(error.contains(QStringLiteral("所有者")));
    missingOwner.owner = QStringLiteral("bad/name");
    QVERIFY(!normalizeAttributeChanges(missingOwner, &normalized, &error));
    QVERIFY(error.contains(QStringLiteral("无效字符")));
    missingOwner.owner = QString(65, QLatin1Char('x'));
    QVERIFY(!normalizeAttributeChanges(missingOwner, &normalized, &error));
    QVERIFY(error.contains(QStringLiteral("64")));

    AttributeChanges missingGroup;
    missingGroup.changeGroup = true;
    missingGroup.group = QStringLiteral("bad\tgroup");
    error.clear();
    QVERIFY(!normalizeAttributeChanges(missingGroup, &normalized, &error));
    QVERIFY(error.contains(QStringLiteral("属组")));

    AttributeChanges badTime;
    badTime.changeModified = true;
    badTime.modifiedSecs = -1;
    error.clear();
    QVERIFY(!normalizeAttributeChanges(badTime, &normalized, &error));
    QVERIFY(error.contains(QStringLiteral("时间")));
    badTime.modifiedSecs = 253402300800LL;
    QVERIFY(!normalizeAttributeChanges(badTime, &normalized, &error));
    badTime.modifiedSecs = 0;
    QVERIFY(normalizeAttributeChanges(badTime, &normalized, &error));
    QCOMPARE(normalized.modifiedSecs, qint64(0));
}

void TestAttributes::editorAppliesChanges()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    const QString fileA = temp.path() + QStringLiteral("/a.txt");
    const QString fileB = temp.path() + QStringLiteral("/b.txt");
    QVERIFY(writeText(fileA, "hello"));
    QVERIFY(writeText(fileB, "world"));

    int succeeded = 0;
    int failed = 0;
    QString firstError;
    QString error;

    QVERIFY2(AttributeEditor::apply(QStringList{fileA, fileB}, modeOnly(0750), &succeeded, &failed,
                                    &firstError, &error),
             qPrintable(error));
    QCOMPARE(succeeded, 2);
    QCOMPARE(failed, 0);
    QVERIFY(firstError.isEmpty());
    QCOMPARE(modeOf(fileA), 0750u);
    QCOMPARE(modeOf(fileB), 0750u);

    AttributeChanges touchTime;
    touchTime.changeMode = true;
    touchTime.mode = 0600;
    touchTime.changeModified = true;
    touchTime.modifiedSecs = 1600000000;
    QVERIFY(AttributeEditor::apply(QStringList{fileA}, touchTime, &succeeded, &failed, &firstError,
                                   &error));
    struct stat status {};
    QVERIFY(::lstat(QFile::encodeName(fileA).constData(), &status) == 0);
    QCOMPARE(static_cast<qint64>(status.st_mtime), qint64(1600000000));
    QCOMPARE(static_cast<quint32>(status.st_mode & 07777), 0600u);

    // 数字 UID/GID 与当前用户一致时跳过 chown，同样应成功。
    AttributeChanges sameOwner;
    sameOwner.changeOwner = true;
    sameOwner.owner = QString::number(static_cast<qulonglong>(::getuid()));
    sameOwner.changeGroup = true;
    sameOwner.group = QString::number(static_cast<qulonglong>(::getgid()));
    QVERIFY2(AttributeEditor::apply(QStringList{fileA}, sameOwner, &succeeded, &failed,
                                    &firstError, &error),
             qPrintable(error));
    QCOMPARE(succeeded, 1);
    QCOMPARE(modeOf(fileA), 0600u);
}

void TestAttributes::editorFailures()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    const QString fileA = temp.path() + QStringLiteral("/a.txt");
    QVERIFY(writeText(fileA, "data"));
    const quint32 initialMode = modeOf(fileA);
    QVERIFY(::symlink(QFile::encodeName(fileA).constData(),
                      QFile::encodeName(temp.path() + QStringLiteral("/link")).constData())
            == 0);
    const QString link = temp.path() + QStringLiteral("/link");
    const QString missing = temp.path() + QStringLiteral("/missing.txt");

    int succeeded = 0;
    int failed = 0;
    QString firstError;
    QString error;
    QVERIFY(!AttributeEditor::apply(QStringList(), modeOnly(0644), &succeeded, &failed,
                                    &firstError, &error));
    QVERIFY(error.contains(QStringLiteral("未选择")));

    error.clear();
    AttributeChanges empty;
    QVERIFY(!AttributeEditor::apply(QStringList{fileA}, empty, &succeeded, &failed, &firstError,
                                    &error));
    QVERIFY(error.contains(QStringLiteral("至少")));
    QCOMPARE(modeOf(fileA), initialMode);

    // 未知所有者：整体拒绝，不修改任何项目。
    AttributeChanges unknownOwner;
    unknownOwner.changeOwner = true;
    unknownOwner.owner = QStringLiteral("no_such_user_miaolan");
    error.clear();
    QVERIFY(!AttributeEditor::apply(QStringList{fileA}, unknownOwner, &succeeded, &failed,
                                    &firstError, &error));
    QVERIFY(error.contains(QStringLiteral("未知的所有者")));

    // 混合批次：成功 1 项，缺失与符号链接各失败 1 项。
    error.clear();
    QVERIFY2(AttributeEditor::apply(QStringList{fileA, missing, link}, modeOnly(0640), &succeeded,
                                    &failed, &firstError, &error),
             qPrintable(error));
    QCOMPARE(succeeded, 1);
    QCOMPARE(failed, 2);
    QVERIFY(firstError.contains(missing));
    QVERIFY(firstError.contains(QStringLiteral("无法读取属性")));
    QCOMPARE(modeOf(fileA), 0640u);

    // 仅符号链接：明确报告不支持。
    error.clear();
    QVERIFY(AttributeEditor::apply(QStringList{link}, modeOnly(0640), &succeeded, &failed,
                                   &firstError, &error));
    QCOMPARE(succeeded, 0);
    QCOMPARE(failed, 1);
    QVERIFY(firstError.contains(QStringLiteral("符号链接")));
}

void TestAttributes::fileActionsRejectsArchive()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    const QString fileA = temp.path() + QStringLiteral("/a.txt");
    QVERIFY(writeText(fileA, "data"));

    int succeeded = 0;
    int failed = 0;
    QString firstError;
    QString error;
    QVERIFY2(commands::FileActions::applyAttributes(QStringList{fileA}, modeOnly(0640), &succeeded,
                                                    &failed, &firstError, &error),
             qPrintable(error));
    QCOMPARE(succeeded, 1);
    QCOMPARE(modeOf(fileA), 0640u);

    error.clear();
    QVERIFY(!commands::FileActions::applyAttributes(
        QStringList{QStringLiteral("archive:/tmp/demo.zip!/inner.txt")}, modeOnly(0640), &succeeded,
        &failed, &firstError, &error));
    QVERIFY(error.contains(QStringLiteral("压缩包")));

    error.clear();
    QVERIFY(!commands::FileActions::applyAttributes(QStringList(), modeOnly(0640), &succeeded,
                                                    &failed, &firstError, &error));
    QVERIFY(error.contains(QStringLiteral("未选择")));
}

QTEST_GUILESS_MAIN(TestAttributes)
#include "test_attributes.moc"
