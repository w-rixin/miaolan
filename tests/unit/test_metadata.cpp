#include "commands/MetadataController.h"
#include "domain/FileMetadata.h"
#include "services/metadata/MetadataStore.h"

#include <QByteArray>
#include <QSignalSpy>
#include <QStringList>
#include <QTemporaryDir>
#include <QVector>
#include <QtTest>

#include <sqlite3.h>

using namespace miaolan;
using namespace miaolan::commands;
using namespace miaolan::domain;
using namespace miaolan::services;

class TestMetadata : public QObject
{
    Q_OBJECT

private slots:
    void storePersistenceAndRemoval();
    void storeRejectsNewerSchema();
    void controllerNormalizesAndPersists();
};

void TestMetadata::storePersistenceAndRemoval()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    const QString dbPath = temp.path() + QStringLiteral("/nested/metadata.db");

    MetadataStore store(dbPath);
    QString error;
    QVERIFY2(store.open(&error), qPrintable(error));
    QCOMPARE(store.schemaVersion(), MetadataStore::kSchemaVersion);

    FileMetadata item;
    item.absPath = temp.path() + QStringLiteral("/root/a.txt");
    item.tags = QStringList{QStringLiteral("合同"), QStringLiteral("待核对")};
    item.rating = 4;
    item.color = QStringLiteral("red");
    item.description = QStringLiteral("第一行\n第二行");
    item.icon = QStringLiteral("folder-documents");
    QVERIFY2(store.save(item, &error), qPrintable(error));

    FileMetadata second;
    second.absPath = temp.path() + QStringLiteral("/root/b.txt");
    second.rating = 2;
    QVERIFY2(store.save(second, &error), qPrintable(error));

    QVector<FileMetadata> items;
    QVERIFY2(store.loadAll(&items, &error), qPrintable(error));
    QCOMPARE(items.size(), 2);
    bool found = false;
    for (const FileMetadata &loaded : items) {
        if (loaded.absPath == item.absPath) {
            found = true;
            QCOMPARE(loaded.tags, item.tags);
            QCOMPARE(loaded.rating, 4);
            QCOMPARE(loaded.color, QStringLiteral("red"));
            QCOMPARE(loaded.description, item.description);
            QCOMPARE(loaded.icon, QStringLiteral("folder-documents"));
        }
    }
    QVERIFY(found);
    store.close();

    MetadataStore reopened(dbPath);
    QVERIFY2(reopened.open(&error), qPrintable(error));
    items.clear();
    QVERIFY(reopened.loadAll(&items, &error));
    QCOMPARE(items.size(), 2);
    QVERIFY2(reopened.remove(second.absPath, &error), qPrintable(error));
    items.clear();
    QVERIFY(reopened.loadAll(&items, &error));
    QCOMPARE(items.size(), 1);
    QCOMPARE(items.first().absPath, item.absPath);
}

void TestMetadata::storeRejectsNewerSchema()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    const QString dbPath = temp.path() + QStringLiteral("/future.db");

    sqlite3 *raw = nullptr;
    const QByteArray encoded = dbPath.toUtf8();
    QCOMPARE(sqlite3_open(encoded.constData(), &raw), SQLITE_OK);
    QCOMPARE(sqlite3_exec(raw, "PRAGMA user_version=9;", nullptr, nullptr, nullptr), SQLITE_OK);
    sqlite3_close(raw);

    MetadataStore store(dbPath);
    QString error;
    QVERIFY(!store.open(&error));
    QVERIFY(error.contains(QStringLiteral("9")));
}

void TestMetadata::controllerNormalizesAndPersists()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    const QString dbPath = temp.path() + QStringLiteral("/metadata.db");
    const QString path = temp.path() + QStringLiteral("/root/a.txt");

    MetadataStore store(dbPath);
    QString error;
    QVERIFY2(store.open(&error), qPrintable(error));
    MetadataController controller(&store);
    QSignalSpy changed(&controller, &MetadataController::metadataChanged);
    QVERIFY(controller.load(&error));
    QCOMPARE(controller.annotatedCount(), 0);

    FileMetadata item;
    item.absPath = QStringLiteral(" ") + path + QStringLiteral(" ");
    item.tags = QStringList{QStringLiteral("  合同 "), QStringLiteral("合同"),
                            QStringLiteral(""), QStringLiteral("待核对")};
    item.rating = 9;
    item.color = QStringLiteral("pink");
    item.description = QStringLiteral("  备注  ");
    item.icon = QStringLiteral(" folder-pictures ");
    QVERIFY2(controller.setMetadata(item, &error), qPrintable(error));
    QCOMPARE(changed.count(), 1);
    QCOMPARE(changed.last().at(0).toString(), path);
    const FileMetadata stored = controller.metadataFor(path);
    QCOMPARE(stored.tags, (QStringList{QStringLiteral("合同"), QStringLiteral("待核对")}));
    QCOMPARE(stored.rating, 5);
    QVERIFY(stored.color.isEmpty());
    QCOMPARE(stored.description, QStringLiteral("备注"));
    QCOMPARE(stored.icon, QStringLiteral("folder-pictures"));

    item.absPath = path;
    item.tags.clear();
    item.description.clear();
    item.color = QStringLiteral("green");
    item.rating = 3;
    item.icon = QStringLiteral("not-a-folder-icon");
    QVERIFY(controller.setMetadata(item));
    QCOMPARE(controller.metadataFor(path).color, QStringLiteral("green"));
    QVERIFY(controller.metadataFor(path).icon.isEmpty());

    // 字段全空等价于清除标注。
    FileMetadata empty;
    empty.absPath = path;
    QVERIFY(controller.setMetadata(empty));
    QCOMPARE(controller.annotatedCount(), 0);
    QVERIFY(controller.metadataFor(path).isEmpty());

    // 再次写入后重启（重新打开数据库）应保留。
    item.color = QStringLiteral("blue");
    item.rating = 2;
    item.tags = QStringList{QStringLiteral("重要")};
    QVERIFY(controller.setMetadata(item));
    store.close();

    MetadataStore reopened(dbPath);
    QVERIFY2(reopened.open(&error), qPrintable(error));
    MetadataController restarted(&reopened);
    QVERIFY(restarted.load(&error));
    QCOMPARE(restarted.annotatedCount(), 1);
    const FileMetadata reloaded = restarted.metadataFor(path);
    QCOMPARE(reloaded.color, QStringLiteral("blue"));
    QCOMPARE(reloaded.rating, 2);
    QCOMPARE(reloaded.tags, QStringList{QStringLiteral("重要")});

    QVERIFY(!restarted.setMetadata(FileMetadata()));
    QVERIFY(restarted.clearMetadata(path));
    QCOMPARE(restarted.annotatedCount(), 0);
}

QTEST_GUILESS_MAIN(TestMetadata)
#include "test_metadata.moc"
