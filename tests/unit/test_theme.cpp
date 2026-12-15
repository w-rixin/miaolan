#include "commands/AppearanceController.h"
#include "domain/ThemeTokens.h"
#include "services/settings/SettingsStore.h"

#include <QFile>
#include <QJsonObject>
#include <QSignalSpy>
#include <QString>
#include <QTemporaryDir>
#include <QtTest>

using namespace miaolan;
using namespace miaolan::domain;

class TestTheme : public QObject
{
    Q_OBJECT

private slots:
    void colorNormalization();
    void presetsAndMerge();
    void jsonRoundTrip();
    void modeKeys();
    void controllerPersistsAcrossReload();
};

void TestTheme::colorNormalization()
{
    QCOMPARE(domain::normalizeThemeColor(QStringLiteral("#ABC")), QStringLiteral("#abc"));
    QCOMPARE(domain::normalizeThemeColor(QStringLiteral("  #A1B2C3 \t")),
             QStringLiteral("#a1b2c3"));
    QCOMPARE(domain::normalizeThemeColor(QStringLiteral("#80FF0000")),
             QStringLiteral("#80ff0000"));
    QVERIFY(domain::normalizeThemeColor(QStringLiteral("red")).isEmpty());
    QVERIFY(domain::normalizeThemeColor(QStringLiteral("#12345")).isEmpty());
    QVERIFY(domain::normalizeThemeColor(QStringLiteral("#GG0000")).isEmpty());
    QVERIFY(domain::normalizeThemeColor(QStringLiteral("abc")).isEmpty());
    QVERIFY(domain::normalizeThemeColor(QString()).isEmpty());
}

void TestTheme::presetsAndMerge()
{
    const ThemeTokens light = ThemeTokens::light();
    const ThemeTokens dark = ThemeTokens::dark();
    QVERIFY(!light.isEmpty());
    QVERIFY(!dark.isEmpty());
    QVERIFY(ThemeTokens().isEmpty());

    // 预置值全部为规范颜色，清洗后往返一致。
    QVERIFY(light.sanitized().toJson() == light.toJson());
    QVERIFY(dark.sanitized().toJson() == dark.toJson());
    QVERIFY(light.bgWindow != dark.bgWindow);
    QVERIFY(light.fgPrimary != dark.fgPrimary);

    ThemeTokens overlay;
    overlay.bgWindow = QStringLiteral("#112233");
    overlay.fgPrimary = QStringLiteral("not-a-color");
    const ThemeTokens mergedLight = ThemeTokens::merged(light, overlay);
    QCOMPARE(mergedLight.bgWindow, QStringLiteral("#112233"));
    QCOMPARE(mergedLight.fgPrimary, light.fgPrimary);
    QCOMPARE(mergedLight.bgSurface, light.bgSurface);

    const ThemeTokens mergedDark = ThemeTokens::merged(dark, overlay);
    QCOMPARE(mergedDark.bgWindow, QStringLiteral("#112233"));
    QCOMPARE(mergedDark.bgSurface, dark.bgSurface);
    QCOMPARE(mergedDark.fgPrimary, dark.fgPrimary);
}

void TestTheme::jsonRoundTrip()
{
    ThemeTokens custom;
    custom.bgWindow = QStringLiteral("#112233");
    custom.border = QStringLiteral("#445566");
    const ThemeTokens restored = ThemeTokens::fromJson(custom.toJson());
    QCOMPARE(restored.bgWindow, QStringLiteral("#112233"));
    QCOMPARE(restored.border, QStringLiteral("#445566"));
    QVERIFY(restored.bgSurface.isEmpty());
    QVERIFY(!restored.isEmpty());

    QJsonObject dirty;
    dirty.insert(QStringLiteral("bgWindow"), QStringLiteral("#ABCDEF"));
    dirty.insert(QStringLiteral("fgPrimary"), QStringLiteral("blue"));
    dirty.insert(QStringLiteral("accent"), QStringLiteral("#abc"));
    const ThemeTokens cleaned = ThemeTokens::fromJson(dirty);
    QCOMPARE(cleaned.bgWindow, QStringLiteral("#abcdef"));
    QCOMPARE(cleaned.accent, QStringLiteral("#abc"));
    QVERIFY(cleaned.fgPrimary.isEmpty());
}

void TestTheme::modeKeys()
{
    QCOMPARE(themeModeKey(ThemeMode::System), QStringLiteral("system"));
    QCOMPARE(themeModeKey(ThemeMode::Light), QStringLiteral("light"));
    QCOMPARE(themeModeKey(ThemeMode::Dark), QStringLiteral("dark"));
    QCOMPARE(static_cast<int>(themeModeFromKey(QStringLiteral("dark"))),
             static_cast<int>(ThemeMode::Dark));
    QCOMPARE(static_cast<int>(themeModeFromKey(QStringLiteral(" LIGHT "))),
             static_cast<int>(ThemeMode::Light));
    QCOMPARE(static_cast<int>(themeModeFromKey(QStringLiteral("bogus"))),
             static_cast<int>(ThemeMode::System));
    QCOMPARE(static_cast<int>(themeModeFromKey(QString())),
             static_cast<int>(ThemeMode::System));
}

void TestTheme::controllerPersistsAcrossReload()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    const QString configDir = temp.path() + QStringLiteral("/cfg");
    QString error;
    {
        services::SettingsStore store(configDir);
        QVERIFY(store.open(&error));
        commands::AppearanceController controller(&store);
        QCOMPARE(static_cast<int>(controller.mode()), static_cast<int>(ThemeMode::System));
        QVERIFY(controller.customTokens().isEmpty());

        QSignalSpy changed(&controller, &commands::AppearanceController::themeChanged);
        controller.setMode(ThemeMode::Dark);
        QCOMPARE(changed.count(), 1);
        controller.setMode(ThemeMode::Dark); // 值未变不重复通知/写盘
        QCOMPARE(changed.count(), 1);

        ThemeTokens custom;
        custom.bgWindow = QStringLiteral("#102030");
        custom.fgPrimary = QStringLiteral("bad");
        controller.setCustomTokens(custom);
        QCOMPARE(changed.count(), 2);
        controller.setCustomTokens(custom); // 清洗后相同，不再通知
        QCOMPARE(changed.count(), 2);
        QCOMPARE(controller.customTokens().bgWindow, QStringLiteral("#102030"));
        QVERIFY(controller.customTokens().fgPrimary.isEmpty());
    }
    {
        services::SettingsStore store(configDir);
        QVERIFY(store.open(&error));
        commands::AppearanceController reloaded(&store);
        QCOMPARE(static_cast<int>(reloaded.mode()), static_cast<int>(ThemeMode::Dark));
        QCOMPARE(reloaded.customTokens().bgWindow, QStringLiteral("#102030"));
        QVERIFY(reloaded.customTokens().fgPrimary.isEmpty());
        reloaded.clearCustomTokens();
        QVERIFY(reloaded.customTokens().isEmpty());
        reloaded.setMode(ThemeMode::Light);
    }
    {
        services::SettingsStore store(configDir);
        QVERIFY(store.open(&error));
        commands::AppearanceController finalController(&store);
        QCOMPARE(static_cast<int>(finalController.mode()), static_cast<int>(ThemeMode::Light));
        QVERIFY(finalController.customTokens().isEmpty());
    }

    // 配置目录不可创建时 open 失败并给出可读错误。
    const QString blockedPath = temp.path() + QStringLiteral("/blocked");
    {
        QFile file(blockedPath);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("x");
    }
    services::SettingsStore blocked(blockedPath);
    QString blockedError;
    QVERIFY(!blocked.open(&blockedError));
    QVERIFY(!blockedError.isEmpty());
}

QTEST_GUILESS_MAIN(TestTheme)
#include "test_theme.moc"
