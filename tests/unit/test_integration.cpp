#include "commands/IntegrationController.h"
#include "domain/MimeApps.h"
#include "platform/linux/DefaultFileManager.h"
#include "services/settings/ConfigTransfer.h"
#include "services/settings/SettingsStore.h"

#include <QDir>
#include <QFile>
#include <QJsonObject>
#include <QJsonValue>
#include <QSignalSpy>
#include <QString>
#include <QTemporaryDir>
#include <QtTest>

using namespace miaolan;

class TestIntegration : public QObject
{
    Q_OBJECT

private slots:
    void mimeAppsEditing();
    void defaultFileManagerRegistration();
    void configBundleValidation();
    void configFileRoundTrip();
    void controllerExportImport();
};

void TestIntegration::mimeAppsEditing()
{
    const QString existing = QStringLiteral(
        "[Default Applications]\n"
        "text/html=firefox.desktop\n"
        "inode/directory=nautilus.desktop;dolphin.desktop\n"
        "\n"
        "[Added Associations]\n"
        "text/plain=gedit.desktop\n");

    bool changed = false;
    const QString updated =
        domain::setDirectoryDefault(existing, QStringLiteral("miaolan.desktop"), &changed);
    QVERIFY(changed);
    QVERIFY(domain::isDirectoryDefault(updated, QStringLiteral("miaolan.desktop")));
    QCOMPARE(domain::directoryDefault(updated), QStringLiteral("miaolan.desktop"));
    QVERIFY(updated.contains(QStringLiteral("text/html=firefox.desktop")));
    QVERIFY(updated.contains(QStringLiteral("[Added Associations]\ntext/plain=gedit.desktop")));

    // 重复写入同一值不产生变化。
    bool again = true;
    QCOMPARE(domain::setDirectoryDefault(updated, QStringLiteral("miaolan.desktop"), &again),
             updated);
    QVERIFY(!again);

    // 清除后其余键与段保持原样。
    bool cleared = false;
    const QString removed = domain::clearDirectoryDefault(updated, &cleared);
    QVERIFY(cleared);
    QVERIFY(domain::directoryDefault(removed).isEmpty());
    QVERIFY(!removed.contains(QStringLiteral("inode/directory=")));
    QVERIFY(removed.contains(QStringLiteral("text/html=firefox.desktop")));
    QVERIFY(removed.contains(QStringLiteral("[Added Associations]\ntext/plain=gedit.desktop")));
    bool clearedAgain = true;
    QCOMPARE(domain::clearDirectoryDefault(removed, &clearedAgain), removed);
    QVERIFY(!clearedAgain);

    // 空文件 → 新建段；仅含其他段 → 保留原文并追加段。
    bool created = false;
    const QString fromEmpty =
        domain::setDirectoryDefault(QString(), QStringLiteral("miaolan.desktop"), &created);
    QVERIFY(created);
    QCOMPARE(fromEmpty,
             QStringLiteral("[Default Applications]\ninode/directory=miaolan.desktop"));

    const QString onlyOther = QStringLiteral("[Added Associations]\ntext/plain=gedit.desktop\n");
    bool appended = false;
    const QString withAppended =
        domain::setDirectoryDefault(onlyOther, QStringLiteral("miaolan.desktop"), &appended);
    QVERIFY(appended);
    QVERIFY(withAppended.startsWith(onlyOther));
    QVERIFY(withAppended.endsWith(
        QStringLiteral("[Default Applications]\ninode/directory=miaolan.desktop")));

    // 非法 desktop id 原样返回。
    bool badChanged = true;
    QCOMPARE(domain::setDirectoryDefault(existing, QStringLiteral("bad/../x.desktop"),
                                         &badChanged),
             existing);
    QVERIFY(!badChanged);
    QVERIFY(!domain::isValidDesktopId(QString()));
    QVERIFY(!domain::isValidDesktopId(QStringLiteral(".desktop")));
    QVERIFY(!domain::isValidDesktopId(QStringLiteral("a b.desktop")));
    QVERIFY(!domain::isValidDesktopId(QStringLiteral("sub/x.desktop")));
    QVERIFY(domain::isValidDesktopId(QStringLiteral("miaolan.desktop")));

    // [Added Associations] 增删：保留已有项、去重、幂等。
    const QString withAdded = QStringLiteral(
        "[Added Associations]\n"
        "inode/directory=peony-folder-handler.desktop;\n"
        "text/plain=gedit.desktop\n");
    bool assocChanged = false;
    const QString assocUpdated = domain::addDirectoryAssociation(
        withAdded, QStringLiteral("miaolan.desktop"), &assocChanged);
    QVERIFY(assocChanged);
    QVERIFY(assocUpdated.contains(QStringLiteral(
        "inode/directory=peony-folder-handler.desktop;miaolan.desktop;")));
    bool assocAgain = true;
    QCOMPARE(domain::addDirectoryAssociation(assocUpdated, QStringLiteral("miaolan.desktop"),
                                             &assocAgain),
             assocUpdated);
    QVERIFY(!assocAgain);
    bool assocRemoved = false;
    const QString assocClean = domain::removeDirectoryAssociation(
        assocUpdated, QStringLiteral("miaolan.desktop"), &assocRemoved);
    QVERIFY(assocRemoved);
    QVERIFY(assocClean.contains(QStringLiteral("inode/directory=peony-folder-handler.desktop;")));
    QVERIFY(!assocClean.contains(QStringLiteral("miaolan.desktop")));
    bool assocEmpty = false;
    const QString createdAssoc = domain::addDirectoryAssociation(
        QStringLiteral("[Default Applications]\n"), QStringLiteral("miaolan.desktop"),
        &assocEmpty);
    QVERIFY(assocEmpty);
    QVERIFY(createdAssoc.contains(QStringLiteral("[Added Associations]\n"
                                                  "inode/directory=miaolan.desktop;")));
}

void TestIntegration::defaultFileManagerRegistration()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    const QString file = temp.path() + QStringLiteral("/nested/cfg/mimeapps.list");
    QString error;
    QVERIFY(!platform::DefaultFileManager::isDefaultInFile(file, &error));
    QVERIFY(error.isEmpty());

    QVERIFY(platform::DefaultFileManager::setDefaultInFile(file, true, &error));
    QVERIFY(error.isEmpty());
    QVERIFY(platform::DefaultFileManager::isDefaultInFile(file, &error));
    // 幂等：再次开启不报错、不改内容。
    QVERIFY(platform::DefaultFileManager::setDefaultInFile(file, true, &error));
    QVERIFY(platform::DefaultFileManager::setDefaultInFile(file, false, &error));
    QVERIFY(!platform::DefaultFileManager::isDefaultInFile(file, &error));

    QCOMPARE(platform::DefaultFileManager::desktopId(), QStringLiteral("miaolan.desktop"));
    QVERIFY(platform::DefaultFileManager::filePath().endsWith(QStringLiteral("/mimeapps.list")));
    QVERIFY(platform::DefaultFileManager::legacyFilePath().endsWith(
        QStringLiteral("/.local/share/applications/mimeapps.list")));
    QVERIFY(platform::DefaultFileManager::desktopFilePath().endsWith(
        QStringLiteral("/ukui-mimeapps.list")));

    // 已有用户配置：其他关联保留。
    {
        QFile preset(file);
        QVERIFY(preset.open(QIODevice::WriteOnly));
        preset.write("[Default Applications]\ntext/html=firefox.desktop\n");
    }
    QVERIFY(platform::DefaultFileManager::setDefaultInFile(file, true, &error));
    QVERIFY(platform::DefaultFileManager::isDefaultInFile(file, &error));
    QFile readBack(file);
    QVERIFY(readBack.open(QIODevice::ReadOnly));
    const QString text = QString::fromUtf8(readBack.readAll());
    QVERIFY(text.contains(QStringLiteral("text/html=firefox.desktop")));
    QVERIFY(text.contains(QStringLiteral("inode/directory=miaolan.desktop")));
    readBack.close();

    // 目标路径被目录占用：读取失败并返回可读错误。
    const QString blocked = temp.path() + QStringLiteral("/as-dir/mimeapps.list");
    QVERIFY(QDir().mkpath(blocked));
    QString blockedError;
    QVERIFY(!platform::DefaultFileManager::setDefaultInFile(blocked, true, &blockedError));
    QVERIFY(!blockedError.isEmpty());
}

void TestIntegration::configBundleValidation()
{
    QJsonObject appearance;
    appearance.insert(QStringLiteral("mode"), QStringLiteral("dark"));
    QJsonObject root;
    root.insert(QStringLiteral("appearance"), appearance);
    root.insert(QStringLiteral("schemaVersion"), 2);
    root.insert(QStringLiteral("zoom"), 3);

    const QJsonObject bundle = services::ConfigTransfer::makeBundle(root, QStringLiteral("9.9.9"));
    QCOMPARE(bundle.value(QStringLiteral("format")).toString(),
             services::ConfigTransfer::formatName());
    QCOMPARE(bundle.value(QStringLiteral("formatVersion")).toInt(),
             services::ConfigTransfer::formatVersion());
    QCOMPARE(bundle.value(QStringLiteral("appVersion")).toString(), QStringLiteral("9.9.9"));

    QJsonObject parsed;
    QString error;
    QVERIFY(services::ConfigTransfer::parseBundle(bundle, &parsed, &error));
    QVERIFY(error.isEmpty());
    QVERIFY(parsed == root);

    QJsonObject wrongFormat = bundle;
    wrongFormat.insert(QStringLiteral("format"), QStringLiteral("other-tool"));
    error.clear();
    QVERIFY(!services::ConfigTransfer::parseBundle(wrongFormat, &parsed, &error));
    QVERIFY(!error.isEmpty());

    QJsonObject future = bundle;
    future.insert(QStringLiteral("formatVersion"), 99);
    error.clear();
    QVERIFY(!services::ConfigTransfer::parseBundle(future, &parsed, &error));
    QVERIFY(error.contains(QStringLiteral("99")));

    QJsonObject missingSettings;
    missingSettings.insert(QStringLiteral("format"), services::ConfigTransfer::formatName());
    missingSettings.insert(QStringLiteral("formatVersion"), 1);
    error.clear();
    QVERIFY(!services::ConfigTransfer::parseBundle(missingSettings, &parsed, &error));
    QVERIFY(!error.isEmpty());
}

void TestIntegration::configFileRoundTrip()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    const QString dirA = temp.path() + QStringLiteral("/a");
    const QString dirB = temp.path() + QStringLiteral("/b");
    const QString exportPath = temp.path() + QStringLiteral("/out/config.json");
    QString error;

    services::SettingsStore storeA(dirA);
    QVERIFY(storeA.open(&error));
    QJsonObject appearance;
    appearance.insert(QStringLiteral("mode"), QStringLiteral("dark"));
    storeA.setValue(QStringLiteral("appearance"), appearance);
    storeA.setValue(QStringLiteral("zoom"), 3);
    QVERIFY(storeA.save(&error));
    QVERIFY(storeA.rootObject().value(QStringLiteral("zoom")).toInt() == 3);

    QVERIFY(services::ConfigTransfer::exportToFile(exportPath, storeA.rootObject(),
                                                   QStringLiteral("1.3.0"), &error));

    services::SettingsStore storeB(dirB);
    QVERIFY(storeB.open(&error));
    QJsonObject imported;
    QVERIFY(services::ConfigTransfer::importFromFile(exportPath, &imported, &error));
    storeB.replaceFrom(imported);
    QVERIFY(storeB.save(&error));

    services::SettingsStore reloadedB(dirB);
    QVERIFY(reloadedB.open(&error));
    QCOMPARE(reloadedB.value(QStringLiteral("zoom")).toInt(), 3);
    QCOMPARE(reloadedB.value(QStringLiteral("appearance")).toObject().value(QStringLiteral("mode"))
                 .toString(),
             QStringLiteral("dark"));

    services::SettingsStore reloadedA(dirA);
    QVERIFY(reloadedA.open(&error));
    QVERIFY(reloadedB.rootObject() == reloadedA.rootObject());

    // 错误分支：不存在的文件、无效 JSON、空导出路径。
    QJsonObject dummy;
    QString badError;
    QVERIFY(!services::ConfigTransfer::importFromFile(temp.path() + QStringLiteral("/missing.json"),
                                                      &dummy, &badError));
    QVERIFY(!badError.isEmpty());

    const QString badJsonPath = temp.path() + QStringLiteral("/bad.json");
    {
        QFile bad(badJsonPath);
        QVERIFY(bad.open(QIODevice::WriteOnly));
        bad.write("not json{");
    }
    badError.clear();
    QVERIFY(!services::ConfigTransfer::importFromFile(badJsonPath, &dummy, &badError));
    QVERIFY(!badError.isEmpty());

    badError.clear();
    QVERIFY(!services::ConfigTransfer::exportToFile(QString(), storeA.rootObject(),
                                                    QStringLiteral("1.3.0"), &badError));
    QVERIFY(!badError.isEmpty());
}

void TestIntegration::controllerExportImport()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    services::SettingsStore store(temp.path() + QStringLiteral("/cfg"));
    QString error;
    QVERIFY(store.open(&error));

    commands::IntegrationController controller(&store);
    QSignalSpy imported(&controller, &commands::IntegrationController::configImported);
    const QString bundlePath = temp.path() + QStringLiteral("/bundle.json");
    QVERIFY(controller.exportConfig(bundlePath, &error));

    // 导出后改动设置，再导入应恢复为导出时内容（整体替换根对象）。
    store.setValue(QStringLiteral("zoom"), 7);
    QVERIFY(!store.value(QStringLiteral("zoom")).isUndefined());
    QVERIFY(controller.importConfig(bundlePath, &error));
    QCOMPARE(imported.count(), 1);
    QVERIFY(store.value(QStringLiteral("zoom")).isUndefined());

    QString badError;
    QVERIFY(!controller.importConfig(temp.path() + QStringLiteral("/missing.json"), &badError));
    QVERIFY(!badError.isEmpty());
    badError.clear();
    QVERIFY(!controller.exportConfig(QString(), &badError));
    QVERIFY(!badError.isEmpty());
}

QTEST_GUILESS_MAIN(TestIntegration)
#include "test_integration.moc"
