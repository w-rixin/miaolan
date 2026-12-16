#include "commands/CommandRegistry.h"
#include "commands/ShortcutController.h"
#include "commands/ShortcutPresets.h"
#include "commands/ToolbarController.h"
#include "services/settings/SettingsStore.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonObject>
#include <QJsonValue>
#include <QKeySequence>
#include <QSignalSpy>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>
#include <QtTest>

using namespace miaolan;

namespace {

QString seqText(const QKeySequence &sequence)
{
    return sequence.toString(QKeySequence::PortableText);
}

void registerSampleCommands(commands::CommandRegistry &registry)
{
    registry.registerCommand(QStringLiteral("file.copy"), QStringLiteral("复制"), []() {},
                             QKeySequence(QStringLiteral("Ctrl+C")));
    registry.registerCommand(QStringLiteral("file.paste"), QStringLiteral("粘贴"), []() {},
                             QKeySequence(QStringLiteral("Ctrl+V")));
    registry.registerCommand(QStringLiteral("file.rename"), QStringLiteral("重命名"), []() {},
                             QKeySequence(QStringLiteral("F2")));
    registry.registerCommand(QStringLiteral("app.find"), QStringLiteral("快速检索"), []() {});
}

void registerToolbarCommands(commands::CommandRegistry &registry)
{
    const QStringList ids{QStringLiteral("nav.back"),      QStringLiteral("nav.forward"),
                          QStringLiteral("nav.up"),        QStringLiteral("nav.refresh"),
                          QStringLiteral("nav.new_tab"),   QStringLiteral("app.find"),
                          QStringLiteral("tools.open_terminal"),
                          QStringLiteral("pane.toggle_dual"), QStringLiteral("view.toggle_tree"),
                          QStringLiteral("view.toggle_hidden"), QStringLiteral("file.copy"),
                          QStringLiteral("file.paste")};
    for (const QString &id : ids) {
        registry.registerCommand(id, id, []() {});
    }
}


void registerPresetCommands(commands::CommandRegistry &registry)
{
    registry.registerCommand(QStringLiteral("nav.refresh"), QStringLiteral("刷新"), []() {},
                             QKeySequence(QStringLiteral("F5")));
    registry.registerCommand(QStringLiteral("file.copy"), QStringLiteral("复制"), []() {},
                             QKeySequence(QStringLiteral("Ctrl+C")));
    registry.registerCommand(QStringLiteral("file.cut"), QStringLiteral("剪切"), []() {},
                             QKeySequence(QStringLiteral("Ctrl+X")));
    registry.registerCommand(QStringLiteral("file.paste"), QStringLiteral("粘贴"), []() {},
                             QKeySequence(QStringLiteral("Ctrl+V")));
    registry.registerCommand(QStringLiteral("file.rename"), QStringLiteral("重命名"), []() {},
                             QKeySequence(QStringLiteral("F2")));
    registry.registerCommand(QStringLiteral("file.trash"), QStringLiteral("删除到回收站"),
                             []() {}, QKeySequence(QStringLiteral("Delete")));
    registry.registerCommand(QStringLiteral("file.new_folder"), QStringLiteral("新建文件夹"),
                             []() {}, QKeySequence(QStringLiteral("Ctrl+Shift+N")));
    registry.registerCommand(QStringLiteral("nav.new_tab"), QStringLiteral("新标签页"), []() {},
                             QKeySequence(QStringLiteral("Ctrl+T")));
    registry.registerCommand(QStringLiteral("nav.close_tab"), QStringLiteral("关闭标签页"),
                             []() {}, QKeySequence(QStringLiteral("Ctrl+W")));
    registry.registerCommand(QStringLiteral("view.mode.details"), QStringLiteral("详细信息"),
                             []() {}, QKeySequence(QStringLiteral("Ctrl+1")));
    registry.registerCommand(QStringLiteral("view.mode.icons"), QStringLiteral("大图标"), []() {},
                             QKeySequence(QStringLiteral("Ctrl+2")));
    registry.registerCommand(QStringLiteral("view.toggle_hidden"), QStringLiteral("显示隐藏文件"),
                             []() {}, QKeySequence(QStringLiteral("Ctrl+H")));
    registry.registerCommand(QStringLiteral("edit.invert_selection"), QStringLiteral("反选"),
                             []() {}, QKeySequence(QStringLiteral("Ctrl+Shift+I")));
    registry.registerCommand(QStringLiteral("app.find"), QStringLiteral("快速检索"), []() {},
                             QKeySequence(QStringLiteral("Ctrl+Shift+F")));
}

} // namespace

class TestCustomize : public QObject
{
    Q_OBJECT

private slots:
    void registryDefaultsAndOverrides();
    void shortcutSerialization();
    void shortcutControllerPersistence();
    void shortcutPresetSchemes();
    void toolbarDefaultsAndEditing();
    void toolbarPersistenceAndRollback();
};

void TestCustomize::registryDefaultsAndOverrides()
{
    commands::CommandRegistry registry;
    registerSampleCommands(registry);
    QCOMPARE(registry.commandIds().size(), 4);
    QCOMPARE(seqText(registry.defaultShortcut(QStringLiteral("file.copy"))),
             QStringLiteral("Ctrl+C"));
    QCOMPARE(seqText(registry.shortcut(QStringLiteral("file.rename"))), QStringLiteral("F2"));
    QVERIFY(!registry.hasShortcutOverride(QStringLiteral("file.rename")));
    QVERIFY(registry.shortcut(QStringLiteral("no.such")).isEmpty());

    QSignalSpy spy(&registry, &commands::CommandRegistry::shortcutsChanged);
    QVERIFY(registry.setShortcutOverride(QStringLiteral("file.rename"),
                                         QKeySequence(QStringLiteral("Ctrl+R"))));
    QCOMPARE(spy.count(), 1);
    QCOMPARE(spy.last().at(0).toString(), QStringLiteral("file.rename"));
    QCOMPARE(seqText(registry.shortcut(QStringLiteral("file.rename"))), QStringLiteral("Ctrl+R"));
    QVERIFY(registry.hasShortcutOverride(QStringLiteral("file.rename")));
    // 重复设置相同覆盖值不重复通知。
    QVERIFY(!registry.setShortcutOverride(QStringLiteral("file.rename"),
                                          QKeySequence(QStringLiteral("Ctrl+R"))));
    QCOMPARE(spy.count(), 1);

    // 冲突查询：排除自身后无人占用。
    QCOMPARE(registry.commandUsingShortcut(QKeySequence(QStringLiteral("Ctrl+C"))),
             QStringLiteral("file.copy"));
    QVERIFY(registry.commandUsingShortcut(QKeySequence(QStringLiteral("Ctrl+C")),
                                          QStringLiteral("file.copy"))
                .isEmpty());
    QVERIFY(registry.commandUsingShortcut(QKeySequence()).isEmpty());

    // 显式取消快捷键（空序列覆盖）。
    QVERIFY(registry.setShortcutOverride(QStringLiteral("file.rename"), QKeySequence()));
    QVERIFY(registry.hasShortcutOverride(QStringLiteral("file.rename")));
    QVERIFY(registry.shortcut(QStringLiteral("file.rename")).isEmpty());

    // 设回默认值等价于移除覆盖。
    QVERIFY(registry.setShortcutOverride(QStringLiteral("file.rename"),
                                         QKeySequence(QStringLiteral("F2"))));
    QVERIFY(!registry.hasShortcutOverride(QStringLiteral("file.rename")));
    QCOMPARE(seqText(registry.shortcut(QStringLiteral("file.rename"))), QStringLiteral("F2"));

    QVERIFY(registry.setShortcutOverride(QStringLiteral("file.rename"),
                                         QKeySequence(QStringLiteral("Ctrl+R"))));
    QVERIFY(registry.clearShortcutOverride(QStringLiteral("file.rename")));
    QVERIFY(!registry.clearShortcutOverride(QStringLiteral("file.rename")));

    registry.setShortcutOverride(QStringLiteral("file.copy"),
                                 QKeySequence(QStringLiteral("Ctrl+Shift+C")));
    registry.setShortcutOverride(QStringLiteral("file.paste"), QKeySequence());
    const int beforeClearAll = spy.count();
    registry.clearAllShortcutOverrides();
    QCOMPARE(spy.count(), beforeClearAll + 2);
    QVERIFY(!registry.hasShortcutOverride(QStringLiteral("file.copy")));
    QVERIFY(!registry.hasShortcutOverride(QStringLiteral("file.paste")));
    QVERIFY(!registry.setShortcutOverride(QStringLiteral("no.such"),
                                          QKeySequence(QStringLiteral("Ctrl+K"))));
}

void TestCustomize::shortcutSerialization()
{
    commands::CommandRegistry registry;
    registerSampleCommands(registry);
    registry.setShortcutOverride(QStringLiteral("file.rename"),
                                 QKeySequence(QStringLiteral("Ctrl+Shift+R")));
    registry.setShortcutOverride(QStringLiteral("file.copy"), QKeySequence());
    const QJsonObject overrides = registry.shortcutOverrides();
    QCOMPARE(overrides.size(), 2);
    QCOMPARE(overrides.value(QStringLiteral("file.rename")).toString(),
             QStringLiteral("Ctrl+Shift+R"));
    QCOMPARE(overrides.value(QStringLiteral("file.copy")).toString(), QStringLiteral(""));

    commands::CommandRegistry reloaded;
    registerSampleCommands(reloaded);
    QJsonObject payload = overrides;
    payload.insert(QStringLiteral("no.such.command"), QStringLiteral("Ctrl+Q"));
    payload.insert(QStringLiteral("file.paste"), 42);
    payload.insert(QStringLiteral("app.find"), QStringLiteral("NotAKey???"));
    const QStringList changed = reloaded.applyShortcutOverrides(payload);
    QCOMPARE(changed.size(), 2);
    QVERIFY(changed.contains(QStringLiteral("file.rename")));
    QVERIFY(changed.contains(QStringLiteral("file.copy")));
    QCOMPARE(seqText(reloaded.shortcut(QStringLiteral("file.rename"))),
             QStringLiteral("Ctrl+Shift+R"));
    QVERIFY(reloaded.shortcut(QStringLiteral("file.copy")).isEmpty());
    QVERIFY(reloaded.hasShortcutOverride(QStringLiteral("file.copy")));
    // 非字符串/未知/无法解析的条目均被忽略，保留默认。
    QVERIFY(!reloaded.hasShortcutOverride(QStringLiteral("file.paste")));
    QCOMPARE(seqText(reloaded.shortcut(QStringLiteral("file.paste"))), QStringLiteral("Ctrl+V"));
    QVERIFY(!reloaded.hasShortcutOverride(QStringLiteral("app.find")));

    // 覆盖值等于默认值时不算自定义。
    QJsonObject sameAsDefault;
    sameAsDefault.insert(QStringLiteral("file.paste"), QStringLiteral("Ctrl+V"));
    QVERIFY(reloaded.applyShortcutOverrides(sameAsDefault).isEmpty());
    QVERIFY(!reloaded.hasShortcutOverride(QStringLiteral("file.paste")));
}

void TestCustomize::shortcutControllerPersistence()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    const QString configDir = temp.path() + QStringLiteral("/cfg");
    QString error;
    {
        services::SettingsStore store(configDir);
        QVERIFY(store.open(&error));
        commands::CommandRegistry registry;
        registerSampleCommands(registry);
        commands::ShortcutController controller(&registry, &store);
        controller.load();
        QCOMPARE(seqText(registry.shortcut(QStringLiteral("file.rename"))), QStringLiteral("F2"));

        // 与其他命令的默认快捷键冲突。
        QVERIFY(!controller.setShortcut(QStringLiteral("file.rename"),
                                        QKeySequence(QStringLiteral("Ctrl+C")), &error));
        QVERIFY(error.contains(QStringLiteral("复制")));
        QCOMPARE(seqText(registry.shortcut(QStringLiteral("file.rename"))), QStringLiteral("F2"));

        error.clear();
        QVERIFY(!controller.setShortcut(QStringLiteral("no.such"),
                                        QKeySequence(QStringLiteral("Ctrl+K")), &error));
        QVERIFY(!error.isEmpty());

        error.clear();
        QVERIFY(controller.setShortcut(QStringLiteral("file.rename"),
                                       QKeySequence(QStringLiteral("Ctrl+R")), &error));
        QCOMPARE(seqText(registry.shortcut(QStringLiteral("file.rename"))), QStringLiteral("Ctrl+R"));
        QVERIFY(registry.hasShortcutOverride(QStringLiteral("file.rename")));

        // 改后的快捷键同样参与冲突检测。
        QVERIFY(!controller.setShortcut(QStringLiteral("file.paste"),
                                        QKeySequence(QStringLiteral("Ctrl+R")), &error));
        QVERIFY(error.contains(QStringLiteral("重命名")));

        // 取消 copy 的快捷键后，Ctrl+C 可让给 paste。
        QVERIFY(controller.setShortcut(QStringLiteral("file.copy"), QKeySequence(), &error));
        QVERIFY(registry.shortcut(QStringLiteral("file.copy")).isEmpty());
        QVERIFY(registry.hasShortcutOverride(QStringLiteral("file.copy")));
        QVERIFY(controller.setShortcut(QStringLiteral("file.paste"),
                                       QKeySequence(QStringLiteral("Ctrl+C")), &error));
        QCOMPARE(seqText(registry.shortcut(QStringLiteral("file.paste"))), QStringLiteral("Ctrl+C"));

        QVERIFY(controller.resetShortcut(QStringLiteral("file.rename"), &error));
        QCOMPARE(seqText(registry.shortcut(QStringLiteral("file.rename"))), QStringLiteral("F2"));
    }
    {
        services::SettingsStore store(configDir);
        QVERIFY(store.open(&error));
        commands::CommandRegistry registry;
        registerSampleCommands(registry);
        commands::ShortcutController controller(&registry, &store);
        controller.load();
        QVERIFY(registry.shortcut(QStringLiteral("file.copy")).isEmpty());
        QVERIFY(registry.hasShortcutOverride(QStringLiteral("file.copy")));
        QCOMPARE(seqText(registry.shortcut(QStringLiteral("file.paste"))), QStringLiteral("Ctrl+C"));
        QCOMPARE(seqText(registry.shortcut(QStringLiteral("file.rename"))), QStringLiteral("F2"));
        QVERIFY(!registry.hasShortcutOverride(QStringLiteral("file.rename")));

        QVERIFY(controller.resetAll(&error));
        QVERIFY(controller.resetAll(&error));
        QVERIFY(!registry.hasShortcutOverride(QStringLiteral("file.copy")));
        QCOMPARE(seqText(registry.shortcut(QStringLiteral("file.copy"))), QStringLiteral("Ctrl+C"));
    }
    {
        services::SettingsStore store(configDir);
        QVERIFY(store.open(&error));
        commands::CommandRegistry registry;
        registerSampleCommands(registry);
        commands::ShortcutController controller(&registry, &store);
        controller.load();
        QVERIFY(!registry.hasShortcutOverride(QStringLiteral("file.paste")));
        QCOMPARE(seqText(registry.shortcut(QStringLiteral("file.paste"))), QStringLiteral("Ctrl+V"));
    }
    // 配置目录不可写：保存失败并回滚内存覆盖与配置快照。
    {
        const QString blockedPath = temp.path() + QStringLiteral("/blocked");
        QFile blocker(blockedPath);
        QVERIFY(blocker.open(QIODevice::WriteOnly));
        blocker.write("x");
        blocker.close();
        services::SettingsStore blocked(blockedPath);
        commands::CommandRegistry registry;
        registerSampleCommands(registry);
        commands::ShortcutController controller(&registry, &blocked);
        error.clear();
        QVERIFY(!controller.setShortcut(QStringLiteral("file.rename"),
                                        QKeySequence(QStringLiteral("Ctrl+R")), &error));
        QVERIFY(!error.isEmpty());
        QVERIFY(!registry.hasShortcutOverride(QStringLiteral("file.rename")));
        QCOMPARE(seqText(registry.shortcut(QStringLiteral("file.rename"))), QStringLiteral("F2"));
        QVERIFY(!blocked.value(QStringLiteral("shortcuts"))
                     .toObject()
                     .contains(QStringLiteral("file.rename")));
    }
}

void TestCustomize::toolbarDefaultsAndEditing()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    services::SettingsStore store(temp.path() + QStringLiteral("/cfg"));
    QString error;
    QVERIFY(store.open(&error));
    commands::CommandRegistry registry;
    registerToolbarCommands(registry);
    commands::ToolbarController controller(&registry, &store);

    QSignalSpy spy(&controller, &commands::ToolbarController::toolbarChanged);
    controller.load();
    QCOMPARE(spy.count(), 1);
    QCOMPARE(controller.items().size(), 11);
    QCOMPARE(controller.items().first(), QStringLiteral("nav.back"));
    QCOMPARE(controller.items().at(4), commands::ToolbarController::separator());
    QCOMPARE(controller.items().last(), QStringLiteral("view.toggle_hidden"));

    QVERIFY(!controller.addItem(QStringLiteral("no.such"), &error));
    QVERIFY(error.contains(QStringLiteral("未知命令")));
    QVERIFY(!controller.addItem(QStringLiteral("nav.back"), &error));
    QVERIFY(error.contains(QStringLiteral("已在工具栏")));

    const int beforeAdd = spy.count();
    QVERIFY(controller.addItem(QStringLiteral("file.copy"), &error));
    QCOMPARE(spy.count(), beforeAdd + 1);
    QCOMPARE(controller.items().last(), QStringLiteral("file.copy"));

    QVERIFY(controller.addSeparator(&error));
    QCOMPARE(controller.items().last(), commands::ToolbarController::separator());
    QVERIFY(controller.addSeparator(&error)); // 末尾重复分隔线被忽略
    QCOMPARE(controller.items().size(), 13);

    QVERIFY(controller.addItem(QStringLiteral("file.paste"), &error));
    // 末尾分隔线无意义：追加命令时顶替它。
    QCOMPARE(controller.items().size(), 13);
    QCOMPARE(controller.items().last(), QStringLiteral("file.paste"));

    // 上移一位：与 file.copy 交换位置。
    const int pasteIndex = controller.items().indexOf(QStringLiteral("file.paste"));
    QVERIFY(pasteIndex > 0);
    QVERIFY(controller.moveItem(pasteIndex, -1, &error));
    QCOMPARE(controller.items().size(), 13);
    const QStringList expectedTail{QStringLiteral("file.paste"), QStringLiteral("file.copy")};
    QCOMPARE(controller.items().mid(controller.items().size() - 2), expectedTail);

    QVERIFY(!controller.moveItem(0, -1, &error));
    QVERIFY(!controller.moveItem(99, 1, &error));
    QVERIFY(controller.moveItem(0, 0, &error));

    QVERIFY(controller.removeAt(controller.items().size() - 1, &error));
    QVERIFY(controller.items().contains(QStringLiteral("file.paste")));
    QVERIFY(!controller.items().contains(QStringLiteral("file.copy")));
    QVERIFY(!controller.removeAt(-1, &error));

    const QStringList messy{QStringLiteral("|"),        QStringLiteral("nav.back"),
                            QStringLiteral("nav.back"), QStringLiteral("bogus"),
                            QStringLiteral("|"),        QStringLiteral("|"),
                            QStringLiteral("nav.up"),   QStringLiteral("|")};
    QVERIFY(controller.setItems(messy, &error));
    const QStringList normalized{QStringLiteral("nav.back"),
                                 commands::ToolbarController::separator(),
                                 QStringLiteral("nav.up")};
    QCOMPARE(controller.items(), normalized);

    // 全部无效的非空输入回退默认项，显式空列表表示清空。
    const QStringList invalid{QStringLiteral("bogus"), QStringLiteral("nope")};
    QVERIFY(controller.setItems(invalid, &error));
    QCOMPARE(controller.items().size(), 11);
    QVERIFY(controller.setItems(QStringList(), &error));
    QVERIFY(controller.items().isEmpty());
    QVERIFY(controller.reset(&error));
    QCOMPARE(controller.items().size(), 11);
}

void TestCustomize::toolbarPersistenceAndRollback()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    const QString configDir = temp.path() + QStringLiteral("/cfg");
    QString error;
    {
        services::SettingsStore store(configDir);
        QVERIFY(store.open(&error));
        commands::CommandRegistry registry;
        registerToolbarCommands(registry);
        commands::ToolbarController controller(&registry, &store);
        controller.load();
        QVERIFY(controller.removeAt(0, &error));
        QVERIFY(controller.addItem(QStringLiteral("file.copy"), &error));
        const int copyIndex = controller.items().indexOf(QStringLiteral("file.copy"));
        QVERIFY(copyIndex > 0);
        QVERIFY(controller.moveItem(copyIndex, -1, &error));
    }
    {
        services::SettingsStore store(configDir);
        QVERIFY(store.open(&error));
        commands::CommandRegistry registry;
        registerToolbarCommands(registry);
        commands::ToolbarController controller(&registry, &store);
        controller.load();
        QVERIFY(!controller.items().contains(QStringLiteral("nav.back")));
        QVERIFY(controller.items().contains(QStringLiteral("file.copy")));
    }
    // 损坏配置（非空但无有效项）回退默认；显式空数组表示空工具栏。
    {
        services::SettingsStore store(temp.path() + QStringLiteral("/badcfg"));
        QVERIFY(store.open(&error));
        store.setValue(QStringLiteral("toolbar"),
                       QJsonArray{QStringLiteral("bogus")});
        QVERIFY(store.save(&error));
        commands::CommandRegistry registry;
        registerToolbarCommands(registry);
        commands::ToolbarController controller(&registry, &store);
        controller.load();
        QCOMPARE(controller.items().size(), 11);
    }
    {
        services::SettingsStore store(temp.path() + QStringLiteral("/emptycfg"));
        QVERIFY(store.open(&error));
        store.setValue(QStringLiteral("toolbar"), QJsonArray());
        QVERIFY(store.save(&error));
        commands::CommandRegistry registry;
        registerToolbarCommands(registry);
        commands::ToolbarController controller(&registry, &store);
        controller.load();
        QVERIFY(controller.items().isEmpty());
    }
    // 配置目录不可写：保存失败并回滚列表与配置快照。
    {
        const QString blockedPath = temp.path() + QStringLiteral("/blocked");
        QFile blocker(blockedPath);
        QVERIFY(blocker.open(QIODevice::WriteOnly));
        blocker.write("x");
        blocker.close();
        services::SettingsStore blocked(blockedPath);
        commands::CommandRegistry registry;
        registerToolbarCommands(registry);
        commands::ToolbarController controller(&registry, &blocked);
        controller.load();
        QCOMPARE(controller.items().size(), 11);
        const QStringList small{QStringLiteral("nav.up")};
        error.clear();
        QVERIFY(!controller.setItems(small, &error));
        QVERIFY(!error.isEmpty());
        QCOMPARE(controller.items().size(), 11);
        QCOMPARE(blocked.value(QStringLiteral("toolbar")).toArray().size(), 11);
    }
}

void TestCustomize::shortcutPresetSchemes()
{
    const QVector<commands::ShortcutPreset> builtins = commands::builtinShortcutPresets();
    QVERIFY(builtins.size() >= 3);
    QCOMPARE(builtins.first().id, QStringLiteral("default"));
    QVERIFY(commands::findBuiltinShortcutPreset(QStringLiteral("classic-fkeys"), nullptr));
    QVERIFY(!commands::findBuiltinShortcutPreset(QStringLiteral("no.such"), nullptr));

    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    const QString configDir = temp.path() + QStringLiteral("/cfg");
    QString error;
    {
        services::SettingsStore store(configDir);
        QVERIFY(store.open(&error));
        commands::CommandRegistry registry;
        registerPresetCommands(registry);
        // 每个内置方案都能无冲突应用（校验预设覆盖与真实默认键位不冲突）。
        for (const commands::ShortcutPreset &preset : builtins) {
            commands::ShortcutController probe(&registry, &store);
            error.clear();
            QVERIFY2(probe.applyPreset(preset.id, &error), qPrintable(preset.id + error));
        }
        commands::ShortcutController controller(&registry, &store);
        controller.load();
        QCOMPARE(controller.presets().size(), builtins.size());
        QVERIFY(controller.applyPreset(QStringLiteral("default"), &error));
        QCOMPARE(controller.activePresetId(), QStringLiteral("default"));

        // 自定义后再套用传统双栏方案：旧覆盖被替换为方案覆盖。
        QVERIFY(controller.setShortcut(QStringLiteral("file.rename"),
                                       QKeySequence(QStringLiteral("Ctrl+R")), &error));
        QVERIFY(controller.activePresetId().isEmpty());
        QVERIFY(controller.applyPreset(QStringLiteral("classic-fkeys"), &error));
        QCOMPARE(controller.activePresetId(), QStringLiteral("classic-fkeys"));
        QCOMPARE(seqText(registry.shortcut(QStringLiteral("file.copy"))), QStringLiteral("F5"));
        QCOMPARE(seqText(registry.shortcut(QStringLiteral("file.cut"))), QStringLiteral("F6"));
        QCOMPARE(seqText(registry.shortcut(QStringLiteral("file.new_folder"))),
                 QStringLiteral("F7"));
        QCOMPARE(seqText(registry.shortcut(QStringLiteral("file.trash"))), QStringLiteral("F8"));
        QCOMPARE(seqText(registry.shortcut(QStringLiteral("nav.refresh"))),
                 QStringLiteral("Ctrl+R"));
        QCOMPARE(seqText(registry.shortcut(QStringLiteral("file.rename"))), QStringLiteral("F2"));
        QVERIFY(!registry.hasShortcutOverride(QStringLiteral("file.rename")));
        QVERIFY(registry.commandUsingShortcut(QKeySequence(QStringLiteral("Ctrl+C"))).isEmpty());

        // 手动修改后回到自定义状态。
        QVERIFY(controller.setShortcut(QStringLiteral("file.paste"),
                                       QKeySequence(QStringLiteral("Ctrl+Shift+V")), &error));
        QVERIFY(controller.activePresetId().isEmpty());

        // 另存当前覆盖为方案。
        QString presetId;
        QVERIFY(!controller.savePreset(QStringLiteral("   "), &presetId, &error));
        QVERIFY(controller.savePreset(QStringLiteral("我的双栏"), &presetId, &error));
        QVERIFY(presetId.startsWith(QStringLiteral("user:")));
        QCOMPARE(controller.presets().size(), builtins.size() + 1);
        QVERIFY(!controller.savePreset(QStringLiteral("我的双栏"), &presetId, &error));
        QVERIFY(!controller.presets().last().builtin);
        QCOMPARE(controller.presets().last().id, presetId);

        // 内置方案不可删除、未知方案报错。
        QVERIFY(!controller.removePreset(QStringLiteral("default"), &error));
        QVERIFY(!controller.removePreset(QStringLiteral("user:999"), &error));
        QVERIFY(!controller.applyPreset(QStringLiteral("bogus"), &error));

        const QString exportPath = temp.path() + QStringLiteral("/shortcuts.json");
        QVERIFY(controller.exportShortcuts(exportPath, &error));
        QVERIFY(QFile::exists(exportPath));
    }
    // 重新载入：方案列表与当前覆盖仍在，可套用自定义方案。
    {
        services::SettingsStore store(configDir);
        QVERIFY(store.open(&error));
        commands::CommandRegistry registry;
        registerPresetCommands(registry);
        commands::ShortcutController controller(&registry, &store);
        controller.load();
        QCOMPARE(seqText(registry.shortcut(QStringLiteral("file.copy"))), QStringLiteral("F5"));
        QCOMPARE(seqText(registry.shortcut(QStringLiteral("file.paste"))),
                 QStringLiteral("Ctrl+Shift+V"));
        QVERIFY(controller.activePresetId().isEmpty());
        QCOMPARE(controller.presets().size(), builtins.size() + 1);
        const QString savedId = controller.presets().last().id;
        QVERIFY(controller.applyPreset(savedId, &error));
        QCOMPARE(controller.activePresetId(), savedId);
        QCOMPARE(seqText(registry.shortcut(QStringLiteral("file.copy"))), QStringLiteral("F5"));

        // 切回默认方案：所有覆盖清空。
        QVERIFY(controller.applyPreset(QStringLiteral("default"), &error));
        QCOMPARE(controller.activePresetId(), QStringLiteral("default"));
        QCOMPARE(seqText(registry.shortcut(QStringLiteral("file.copy"))), QStringLiteral("Ctrl+C"));
        QCOMPARE(seqText(registry.shortcut(QStringLiteral("nav.refresh"))), QStringLiteral("F5"));
        const QStringList allIds = registry.commandIds();
        for (const QString &id : allIds) {
            QVERIFY(!registry.hasShortcutOverride(id));
        }

        // 精简方案：取消低频键位，其余保持默认。
        QVERIFY(controller.applyPreset(QStringLiteral("essentials"), &error));
        QVERIFY(registry.hasShortcutOverride(QStringLiteral("nav.new_tab")));
        QVERIFY(registry.shortcut(QStringLiteral("nav.new_tab")).isEmpty());
        QVERIFY(registry.shortcut(QStringLiteral("view.mode.details")).isEmpty());
        QCOMPARE(seqText(registry.shortcut(QStringLiteral("file.copy"))), QStringLiteral("Ctrl+C"));

        // 删除已保存方案：若为当前方案则回到自定义。
        QVERIFY(controller.applyPreset(savedId, &error));
        QVERIFY(controller.removePreset(savedId, &error));
        QVERIFY(controller.activePresetId().isEmpty());
        QCOMPARE(controller.presets().size(), builtins.size());
    }
    // 导入导出与冲突校验。
    {
        const QString configDir2 = temp.path() + QStringLiteral("/cfg2");
        services::SettingsStore store(configDir2);
        QVERIFY(store.open(&error));
        commands::CommandRegistry registry;
        registerPresetCommands(registry);
        commands::ShortcutController controller(&registry, &store);
        controller.load();

        const QString exportPath = temp.path() + QStringLiteral("/shortcuts-export.json");
        QVERIFY(controller.applyPreset(QStringLiteral("classic-fkeys"), &error));
        QVERIFY(controller.exportShortcuts(exportPath, &error));
        QVERIFY(controller.applyPreset(QStringLiteral("default"), &error));
        QCOMPARE(seqText(registry.shortcut(QStringLiteral("file.copy"))), QStringLiteral("Ctrl+C"));
        QVERIFY(controller.importShortcuts(exportPath, &error));
        QCOMPARE(seqText(registry.shortcut(QStringLiteral("file.copy"))), QStringLiteral("F5"));
        QVERIFY(controller.activePresetId().isEmpty()); // 导入视为自定义

        // 冲突方案被拒绝且不改动现状。
        const QString conflictPath = temp.path() + QStringLiteral("/conflict.json");
        QFile conflictFile(conflictPath);
        QVERIFY(conflictFile.open(QIODevice::WriteOnly));
        conflictFile.write(
            R"({"format":"miaolan-shortcuts","version":1,"shortcuts":{"file.copy":"F2"}})");
        conflictFile.close();
        error.clear();
        QVERIFY(!controller.importShortcuts(conflictPath, &error));
        QVERIFY(error.contains(QStringLiteral("重命名")));
        QCOMPARE(seqText(registry.shortcut(QStringLiteral("file.copy"))), QStringLiteral("F5"));

        // 非法文件与错误格式。
        const QString badPath = temp.path() + QStringLiteral("/bad.json");
        QFile badFile(badPath);
        QVERIFY(badFile.open(QIODevice::WriteOnly));
        badFile.write("not json");
        badFile.close();
        QVERIFY(!controller.importShortcuts(badPath, &error));
        QVERIFY(!controller.importShortcuts(temp.path() + QStringLiteral("/missing.json"),
                                           &error));
        const QString wrongFormat = temp.path() + QStringLiteral("/wrong.json");
        QFile wrongFile(wrongFormat);
        QVERIFY(wrongFile.open(QIODevice::WriteOnly));
        wrongFile.write(R"({"format":"other","version":1,"shortcuts":{}})");
        wrongFile.close();
        QVERIFY(!controller.importShortcuts(wrongFormat, &error));
    }
    // 配置不可写：套用方案与另存方案失败并回滚。
    {
        const QString blockedPath = temp.path() + QStringLiteral("/blocked-scheme");
        QFile blocker(blockedPath);
        QVERIFY(blocker.open(QIODevice::WriteOnly));
        blocker.write("x");
        blocker.close();
        services::SettingsStore blocked(blockedPath);
        commands::CommandRegistry registry;
        registerPresetCommands(registry);
        commands::ShortcutController controller(&registry, &blocked);
        error.clear();
        QVERIFY(!controller.applyPreset(QStringLiteral("classic-fkeys"), &error));
        QVERIFY(!error.isEmpty());
        QCOMPARE(seqText(registry.shortcut(QStringLiteral("file.copy"))), QStringLiteral("Ctrl+C"));
        QVERIFY(!registry.hasShortcutOverride(QStringLiteral("file.copy")));
        QString savedId;
        QVERIFY(!controller.savePreset(QStringLiteral("x"), &savedId, &error));
    }
}

QTEST_GUILESS_MAIN(TestCustomize)
#include "test_customize.moc"
