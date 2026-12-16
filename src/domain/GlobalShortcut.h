#pragma once

#include <QKeySequence>
#include <QString>

namespace miaolan {
namespace domain {

enum class GlobalShortcutError {
    None,
    Empty,
    MultipleKeys,
    UnsupportedKey,
    NeedsModifier,
};

// 全局热键描述：把 Qt 键序列解析为 X11 keysym 与修饰键（仅 Ctrl/Alt/Shift/Meta）。
struct GlobalShortcut {
    bool valid = false;
    unsigned long keySym = 0; // X11 key symbol（如 'q'=0x71、F5=0xffc2）
    int modifiers = 0;        // Qt::KeyboardModifiers 位
    GlobalShortcutError error = GlobalShortcutError::Empty;
};

// 解析单个组合键：
//   主键支持 字母 A–Z、数字 0–9、F1–F24、Space/Tab/Backspace/Return/Enter/Escape/
//   Insert/Delete/Home/End/PageUp/PageDown/方向键/Print/Pause；其余主键返回 UnsupportedKey。
//   除 F1–F24 外，须至少搭配 Ctrl/Alt/Super 之一（仅 Shift 不算）；其余修饰位被忽略。
GlobalShortcut parseGlobalShortcut(const QKeySequence &sequence);

// 解析错误的中文说明（None 返回空串）。
QString globalShortcutErrorText(GlobalShortcutError error);

} // namespace domain
} // namespace miaolan
