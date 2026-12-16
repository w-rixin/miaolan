#include "commands/GlobalHotkeyController.h"
#include "domain/GlobalShortcut.h"
#include "platform/linux/GlobalHotkey.h"
#include "services/settings/SettingsStore.h"

#include <QJsonValue>
#include <QKeySequence>
#include <QSignalSpy>
#include <QString>
#include <QTemporaryDir>
#include <QtGlobal>
#include <QtTest>

using namespace miaolan;

class TestGlobalHotkey : public QObject
{
    Q_OBJECT

private slots:
    void parseSequences();
    void parseErrors();
    void errorTexts();
    void controllerValidation();
    void controllerPersistence();
};

void TestGlobalHotkey::parseSequences()
{
    const domain::GlobalShortcut letter =
        domain::parseGlobalShortcut(QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_Q));
    QVERIFY(letter.valid);
    QCOMPARE(letter.keySym, 0x71ul);
    QCOMPARE(letter.modifiers, static_cast<int>(Qt::ControlModifier) | static_cast<int>(Qt::AltModifier));
    QVERIFY(letter.error == domain::GlobalShortcutError::None);

    const domain::GlobalShortcut upper =
        domain::parseGlobalShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_Z));
    QVERIFY(upper.valid);
    QCOMPARE(upper.keySym, 0x7aul);
    QCOMPARE(upper.modifiers,
             static_cast<int>(Qt::ControlModifier) | static_cast<int>(Qt::ShiftModifier));

    const domain::GlobalShortcut digit =
        domain::parseGlobalShortcut(QKeySequence(Qt::META | Qt::Key_1));
    QVERIFY(digit.valid);
    QCOMPARE(digit.keySym, 0x31ul);
    QCOMPARE(digit.modifiers, static_cast<int>(Qt::MetaModifier));

    const domain::GlobalShortcut function =
        domain::parseGlobalShortcut(QKeySequence(Qt::Key_F5));
    QVERIFY(function.valid);
    QCOMPARE(function.keySym, 0xffc2ul);
    QCOMPARE(function.modifiers, 0);

    const domain::GlobalShortcut f12 =
        domain::parseGlobalShortcut(QKeySequence(Qt::ALT | Qt::Key_F12));
    QVERIFY(f12.valid);
    QCOMPARE(f12.keySym, 0xffc9ul);
    QCOMPARE(f12.modifiers, static_cast<int>(Qt::AltModifier));

    const domain::GlobalShortcut f24 =
        domain::parseGlobalShortcut(QKeySequence(Qt::Key_F24));
    QVERIFY(f24.valid);
    QCOMPARE(f24.keySym, 0xffd5ul);

    // 键盘小键盘修饰（KeypadModifier）等非全局修饰位被忽略。
    const domain::GlobalShortcut keypad = domain::parseGlobalShortcut(
        QKeySequence(Qt::CTRL | Qt::KeypadModifier | Qt::Key_1));
    QVERIFY(keypad.valid);
    QCOMPARE(keypad.keySym, 0x31ul);
    QCOMPARE(keypad.modifiers, static_cast<int>(Qt::ControlModifier));

    struct SpecialCase {
        int key;
        unsigned long keySym;
    };
    const SpecialCase cases[] = {
        {Qt::Key_Space, 0x20ul},    {Qt::Key_Tab, 0xff09ul},     {Qt::Key_Backspace, 0xff08ul},
        {Qt::Key_Return, 0xff0dul}, {Qt::Key_Enter, 0xff8dul},   {Qt::Key_Escape, 0xff1bul},
        {Qt::Key_Insert, 0xff63ul}, {Qt::Key_Delete, 0xfffful},  {Qt::Key_Home, 0xff50ul},
        {Qt::Key_End, 0xff57ul},    {Qt::Key_PageUp, 0xff55ul},  {Qt::Key_PageDown, 0xff56ul},
        {Qt::Key_Left, 0xff51ul},   {Qt::Key_Up, 0xff52ul},      {Qt::Key_Right, 0xff53ul},
        {Qt::Key_Down, 0xff54ul},   {Qt::Key_Print, 0xff61ul},   {Qt::Key_Pause, 0xff13ul},
    };
    for (const SpecialCase &entry : cases) {
        const domain::GlobalShortcut parsed =
            domain::parseGlobalShortcut(QKeySequence(Qt::CTRL | entry.key));
        QVERIFY(parsed.valid);
        QCOMPARE(parsed.keySym, entry.keySym);
        QCOMPARE(parsed.modifiers, static_cast<int>(Qt::ControlModifier));
    }
}

void TestGlobalHotkey::parseErrors()
{
    using domain::GlobalShortcutError;

    const domain::GlobalShortcut empty = domain::parseGlobalShortcut(QKeySequence());
    QVERIFY(!empty.valid);
    QVERIFY(empty.error == GlobalShortcutError::Empty);

    const domain::GlobalShortcut multiple = domain::parseGlobalShortcut(
        QKeySequence(QStringLiteral("Ctrl+K, Ctrl+C"), QKeySequence::PortableText));
    QVERIFY(!multiple.valid);
    QVERIFY(multiple.error == GlobalShortcutError::MultipleKeys);

    const domain::GlobalShortcut bareLetter =
        domain::parseGlobalShortcut(QKeySequence(Qt::Key_Q));
    QVERIFY(!bareLetter.valid);
    QVERIFY(bareLetter.error == GlobalShortcutError::NeedsModifier);

    const domain::GlobalShortcut shiftOnly =
        domain::parseGlobalShortcut(QKeySequence(Qt::SHIFT | Qt::Key_Q));
    QVERIFY(!shiftOnly.valid);
    QVERIFY(shiftOnly.error == GlobalShortcutError::NeedsModifier);

    const domain::GlobalShortcut bareSpace =
        domain::parseGlobalShortcut(QKeySequence(Qt::Key_Space));
    QVERIFY(!bareSpace.valid);
    QVERIFY(bareSpace.error == GlobalShortcutError::NeedsModifier);

    const domain::GlobalShortcut bareDelete =
        domain::parseGlobalShortcut(QKeySequence(Qt::Key_Delete));
    QVERIFY(!bareDelete.valid);
    QVERIFY(bareDelete.error == GlobalShortcutError::NeedsModifier);

    const domain::GlobalShortcut plus =
        domain::parseGlobalShortcut(QKeySequence(Qt::CTRL | Qt::Key_Plus));
    QVERIFY(!plus.valid);
    QVERIFY(plus.error == GlobalShortcutError::UnsupportedKey);

    const domain::GlobalShortcut bracket =
        domain::parseGlobalShortcut(QKeySequence(Qt::CTRL | Qt::Key_BracketLeft));
    QVERIFY(!bracket.valid);
    QVERIFY(bracket.error == GlobalShortcutError::UnsupportedKey);

    const domain::GlobalShortcut f25 =
        domain::parseGlobalShortcut(QKeySequence(Qt::Key_F25));
    QVERIFY(!f25.valid);
    QVERIFY(f25.error == GlobalShortcutError::UnsupportedKey);
}

void TestGlobalHotkey::errorTexts()
{
    QVERIFY(domain::globalShortcutErrorText(domain::GlobalShortcutError::None).isEmpty());
    QVERIFY(!domain::globalShortcutErrorText(domain::GlobalShortcutError::Empty).isEmpty());
    QVERIFY(!domain::globalShortcutErrorText(domain::GlobalShortcutError::MultipleKeys).isEmpty());
    QVERIFY(!domain::globalShortcutErrorText(domain::GlobalShortcutError::UnsupportedKey).isEmpty());
    QVERIFY(!domain::globalShortcutErrorText(domain::GlobalShortcutError::NeedsModifier).isEmpty());
}

void TestGlobalHotkey::controllerValidation()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    services::SettingsStore store(temp.path() + QStringLiteral("/cfg"));
    QString error;
    QVERIFY(store.open(&error));

    platform::GlobalHotkey grabber;
    commands::GlobalHotkeyController controller(&grabber, &store);
    QSignalSpy changed(&controller, &commands::GlobalHotkeyController::shortcutChanged);
    controller.load();
    QVERIFY(controller.shortcutText().isEmpty());
    QVERIFY(controller.currentSequence().isEmpty());
    QVERIFY(!controller.isActive());
    QVERIFY(changed.count() >= 1);
    QVERIFY(!grabber.isRegistered());

    // 未启用时清除是幂等的，并写入空串。
    QVERIFY(controller.clearShortcut(&error));
    QVERIFY(error.isEmpty());
    QVERIFY(controller.shortcutText().isEmpty());
    QVERIFY(store.value(QStringLiteral("globalHotkey")).isString());
    QVERIFY(store.value(QStringLiteral("globalHotkey")).toString().isEmpty());

    const int before = changed.count();
    error.clear();
    QVERIFY(!controller.setShortcut(QKeySequence(Qt::Key_Q), &error));
    QVERIFY(error.contains(QStringLiteral("修饰")));

    error.clear();
    QVERIFY(!controller.setShortcut(QKeySequence(Qt::CTRL | Qt::Key_Plus), &error));
    QVERIFY(!error.isEmpty());

    error.clear();
    QVERIFY(!controller.setShortcut(
        QKeySequence(QStringLiteral("Ctrl+K, Ctrl+C"), QKeySequence::PortableText), &error));
    QVERIFY(error.contains(QStringLiteral("单个")));

    QCOMPARE(changed.count(), before);
    QVERIFY(controller.shortcutText().isEmpty());
    QVERIFY(!controller.isActive());

    commands::GlobalHotkeyController noGrabber(nullptr, &store);
    error.clear();
    QVERIFY(!noGrabber.setShortcut(QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_Q), &error));
    QVERIFY(!error.isEmpty());
}

void TestGlobalHotkey::controllerPersistence()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    services::SettingsStore store(temp.path() + QStringLiteral("/cfg"));
    QString error;
    QVERIFY(store.open(&error));

    platform::GlobalHotkey grabber;
    commands::GlobalHotkeyController controller(&grabber, &store);
    controller.load();

    const QKeySequence wanted(Qt::CTRL | Qt::ALT | Qt::Key_Q);
    const QString wantedText = wanted.toString(QKeySequence::PortableText);
    QVERIFY(!wantedText.isEmpty());
    const bool hasDisplay = !qEnvironmentVariableIsEmpty("DISPLAY");

    error.clear();
    const bool ok = controller.setShortcut(wanted, &error);
    if (hasDisplay) {
        QVERIFY2(ok, qPrintable(error));
        QVERIFY(error.isEmpty());
        QVERIFY(controller.isActive());
        QCOMPARE(controller.shortcutText(), wantedText);
        QCOMPARE(store.value(QStringLiteral("globalHotkey")).toString(), wantedText);

        // 清除 → 停用、释放抓取并写入空串。
        error.clear();
        QVERIFY(controller.clearShortcut(&error));
        QVERIFY(!controller.isActive());
        QVERIFY(controller.shortcutText().isEmpty());
        QCOMPARE(store.value(QStringLiteral("globalHotkey")).toString(), QString());
    } else {
        // 无 X11 显示：注册失败且不写入配置，配置保持未设置。
        QVERIFY(!ok);
        QVERIFY(!error.isEmpty());
        QVERIFY(!controller.isActive());
        QVERIFY(controller.shortcutText().isEmpty());
        QVERIFY(store.value(QStringLiteral("globalHotkey")).isUndefined());
    }

    // 释放第一个实例可能占用的键，再手工写入配置模拟重启。
    controller.clearShortcut();
    store.setValue(QStringLiteral("globalHotkey"), wantedText);
    QVERIFY(store.save(&error));

    platform::GlobalHotkey grabber2;
    commands::GlobalHotkeyController reloaded(&grabber2, &store);
    QSignalSpy reloadedChanged(&reloaded, &commands::GlobalHotkeyController::shortcutChanged);
    reloaded.load();
    QCOMPARE(reloaded.shortcutText(), wantedText);
    QVERIFY(reloaded.currentSequence() == wanted);
    QVERIFY(reloadedChanged.count() >= 1);
    if (hasDisplay) {
        QVERIFY(reloaded.isActive());
    } else {
        QVERIFY(!reloaded.isActive());
    }

    // 非法文本：视为未启用，不激活、不保留文本。
    store.setValue(QStringLiteral("globalHotkey"), QStringLiteral("NotAValidHotkey???"));
    QVERIFY(store.save(&error));
    platform::GlobalHotkey grabber3;
    commands::GlobalHotkeyController invalid(&grabber3, &store);
    invalid.load();
    QVERIFY(invalid.shortcutText().isEmpty());
    QVERIFY(invalid.currentSequence().isEmpty());
    QVERIFY(!invalid.isActive());

    // 非字符串值：忽略。
    store.setValue(QStringLiteral("globalHotkey"), 42);
    QVERIFY(store.save(&error));
    platform::GlobalHotkey grabber4;
    commands::GlobalHotkeyController nonString(&grabber4, &store);
    nonString.load();
    QVERIFY(nonString.shortcutText().isEmpty());
    QVERIFY(!nonString.isActive());
}

QTEST_GUILESS_MAIN(TestGlobalHotkey)
#include "test_globalhotkey.moc"
