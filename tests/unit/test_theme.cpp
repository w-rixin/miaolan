#include "commands/AppearanceController.h"
#include "domain/ThemeTokens.h"
#include "domain/ViewTypes.h"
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
    void fontPointSizePersistsAndClamps();
    void rowHeightTracksFontSize();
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

void TestTheme::fontPointSizePersistsAndClamps()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    const QString configDir = temp.path() + QStringLiteral("/cfg");
    QString error;
    {
        services::SettingsStore store(configDir);
        QVERIFY(store.open(&error));
        commands::AppearanceController controller(&store);
        QCOMPARE(controller.uiFontPointSize(), 0); // 默认跟随系统

        QSignalSpy changed(&controller, &commands::AppearanceController::uiFontChanged);
        controller.setUiFontPointSize(14);
        QCOMPARE(controller.uiFontPointSize(), 14);
        QCOMPARE(changed.count(), 1);
        controller.setUiFontPointSize(14); // 值未变不重复通知
        QCOMPARE(changed.count(), 1);
    }
    {
        services::SettingsStore store(configDir);
        QVERIFY(store.open(&error));
        commands::AppearanceController reloaded(&store);
        QCOMPARE(reloaded.uiFontPointSize(), 14);
    }
    {
        services::SettingsStore store(configDir);
        QVERIFY(store.open(&error));
        commands::AppearanceController controller(&store);
        controller.setUiFontPointSize(3); // 低于下限钳到 8
        QCOMPARE(controller.uiFontPointSize(), 8);
        controller.setUiFontPointSize(99); // 高于上限钳到 20
        QCOMPARE(controller.uiFontPointSize(), 20);
        controller.setUiFontPointSize(0); // 恢复跟随系统，值 0 持久化
    }
    {
        services::SettingsStore store(configDir);
        QVERIFY(store.open(&error));
        commands::AppearanceController reloaded(&store);
        QCOMPARE(reloaded.uiFontPointSize(), 0);
    }
}

void TestTheme::rowHeightTracksFontSize()
{
    // 跟随系统时保持密度基准行高。
    QCOMPARE(rowHeightForDensityAndFont(kDensityCompact, 0), 20);
    QCOMPARE(rowHeightForDensityAndFont(kDensityNormal, 0), 24);
    QCOMPARE(rowHeightForDensityAndFont(kDensityRelaxed, 0), 32);

    // 字号变大后行高随之增长，且不小于密度基准。
    QVERIFY(rowHeightForDensityAndFont(kDensityNormal, 14) > rowHeightForDensity(kDensityNormal));
    QVERIFY(rowHeightForDensityAndFont(kDensityNormal, 18) > rowHeightForDensityAndFont(kDensityNormal, 14));
    QCOMPARE(rowHeightForDensityAndFont(kDensityCompact, 9), 20);

    // 行高随字号单调递增（各档位）。
    int previous = 0;
    for (int pt = 8; pt <= 20; ++pt) {
        const int h = rowHeightForDensityAndFont(kDensityNormal, pt);
        QVERIFY(h >= previous);
        previous = h;
    }
}

QTEST_GUILESS_MAIN(TestTheme)
#include "test_theme.moc"
