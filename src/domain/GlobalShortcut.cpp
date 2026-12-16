#include "domain/GlobalShortcut.h"

namespace miaolan {
namespace domain {
namespace {

struct SpecialKey {
    int key;
    unsigned long keySym;
};

// 常用功能键的 X11 keysym（XK_* 数值）。
const SpecialKey kSpecialKeys[] = {
    {Qt::Key_Space, 0x20u},     {Qt::Key_Tab, 0xff09u},     {Qt::Key_Backspace, 0xff08u},
    {Qt::Key_Return, 0xff0du},  {Qt::Key_Enter, 0xff8du},   {Qt::Key_Escape, 0xff1bu},
    {Qt::Key_Insert, 0xff63u},  {Qt::Key_Delete, 0xffffu},  {Qt::Key_Home, 0xff50u},
    {Qt::Key_End, 0xff57u},     {Qt::Key_PageUp, 0xff55u},  {Qt::Key_PageDown, 0xff56u},
    {Qt::Key_Left, 0xff51u},    {Qt::Key_Up, 0xff52u},      {Qt::Key_Right, 0xff53u},
    {Qt::Key_Down, 0xff54u},    {Qt::Key_Print, 0xff61u},   {Qt::Key_Pause, 0xff13u},
};

// 主键 → keysym；allowBare 表示可独立作为全局热键（不需要 Ctrl/Alt/Super）。
bool mapKey(int key, unsigned long *keySym, bool *allowBare)
{
    if (key >= Qt::Key_A && key <= Qt::Key_Z) {
        *keySym = 0x61u + static_cast<unsigned long>(key - Qt::Key_A);
        *allowBare = false;
        return true;
    }
    if (key >= Qt::Key_0 && key <= Qt::Key_9) {
        *keySym = 0x30u + static_cast<unsigned long>(key - Qt::Key_0);
        *allowBare = false;
        return true;
    }
    if (key >= Qt::Key_F1 && key <= Qt::Key_F24) {
        *keySym = 0xffbeu + static_cast<unsigned long>(key - Qt::Key_F1);
        *allowBare = true;
        return true;
    }
    for (const SpecialKey &entry : kSpecialKeys) {
        if (entry.key == key) {
            *keySym = entry.keySym;
            *allowBare = false;
            return true;
        }
    }
    return false;
}

} // namespace

GlobalShortcut parseGlobalShortcut(const QKeySequence &sequence)
{
    GlobalShortcut result;
    if (sequence.isEmpty()) {
        result.error = GlobalShortcutError::Empty;
        return result;
    }
    if (sequence.count() != 1) {
        result.error = GlobalShortcutError::MultipleKeys;
        return result;
    }

    const int combination = sequence[0];
    const int keyCode = combination & ~static_cast<int>(Qt::KeyboardModifierMask);
    const int rawModifiers = combination & static_cast<int>(Qt::KeyboardModifierMask);
    int modifiers = 0;
    if (rawModifiers & static_cast<int>(Qt::ControlModifier)) {
        modifiers |= static_cast<int>(Qt::ControlModifier);
    }
    if (rawModifiers & static_cast<int>(Qt::AltModifier)) {
        modifiers |= static_cast<int>(Qt::AltModifier);
    }
    if (rawModifiers & static_cast<int>(Qt::ShiftModifier)) {
        modifiers |= static_cast<int>(Qt::ShiftModifier);
    }
    if (rawModifiers & static_cast<int>(Qt::MetaModifier)) {
        modifiers |= static_cast<int>(Qt::MetaModifier);
    }

    unsigned long keySym = 0;
    bool allowBare = false;
    if (!mapKey(keyCode, &keySym, &allowBare)) {
        result.error = GlobalShortcutError::UnsupportedKey;
        return result;
    }
    const bool hasStrongModifier = (modifiers & static_cast<int>(Qt::ControlModifier)) != 0
                                   || (modifiers & static_cast<int>(Qt::AltModifier)) != 0
                                   || (modifiers & static_cast<int>(Qt::MetaModifier)) != 0;
    if (!allowBare && !hasStrongModifier) {
        result.error = GlobalShortcutError::NeedsModifier;
        return result;
    }

    result.valid = true;
    result.keySym = keySym;
    result.modifiers = modifiers;
    result.error = GlobalShortcutError::None;
    return result;
}

QString globalShortcutErrorText(GlobalShortcutError error)
{
    switch (error) {
    case GlobalShortcutError::None:
        return QString();
    case GlobalShortcutError::Empty:
        return QStringLiteral("未指定快捷键");
    case GlobalShortcutError::MultipleKeys:
        return QStringLiteral("仅支持单个组合键");
    case GlobalShortcutError::UnsupportedKey:
        return QStringLiteral("不支持该主键，请使用字母、数字、F1–F24 或常用功能键");
    case GlobalShortcutError::NeedsModifier:
        return QStringLiteral("请搭配 Ctrl、Alt 或 Super 修饰键（仅 Shift 不算）");
    }
    return QString();
}

} // namespace domain
} // namespace miaolan
