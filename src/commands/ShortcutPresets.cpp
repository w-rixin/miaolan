#include "commands/ShortcutPresets.h"

#include <QJsonValue>

#include <initializer_list>
#include <utility>

namespace miaolan {
namespace commands {
namespace {

// 文本值约定："" 表示显式取消快捷键；其余为 QKeySequence::PortableText。
QJsonObject overrides(std::initializer_list<std::pair<const char *, const char *>> items)
{
    QJsonObject object;
    for (const auto &item : items) {
        object.insert(QString::fromLatin1(item.first), QString::fromLatin1(item.second));
    }
    return object;
}

} // namespace

QVector<ShortcutPreset> builtinShortcutPresets()
{
    QVector<ShortcutPreset> presets;

    ShortcutPreset defaults;
    defaults.id = QStringLiteral("default");
    defaults.name = QStringLiteral("秒览默认");
    defaults.description = QStringLiteral("秒览出厂快捷键方案");
    presets.append(defaults);

    ShortcutPreset classic;
    classic.id = QStringLiteral("classic-fkeys");
    classic.name = QStringLiteral("传统双栏（F 键）");
    classic.description = QStringLiteral("F5 复制、F6 剪切、F7 新建文件夹、F8 删除到回收站、Ctrl+R 刷新（贴近 Total Commander / Directory Opus 习惯）");
    classic.overrides = overrides({
        {"nav.refresh", "Ctrl+R"},
        {"file.copy", "F5"},
        {"file.cut", "F6"},
        {"file.new_folder", "F7"},
        {"file.trash", "F8"},
    });
    presets.append(classic);

    ShortcutPreset essentials;
    essentials.id = QStringLiteral("essentials");
    essentials.name = QStringLiteral("精简键位");
    essentials.description = QStringLiteral("保留文件操作与导航核心键位，关闭标签与视图切换类快捷键以减少误触");
    essentials.overrides = overrides({
        {"nav.new_tab", ""},
        {"nav.close_tab", ""},
        {"view.mode.details", ""},
        {"view.mode.icons", ""},
        {"view.mode.columns", ""},
        {"view.toggle_hidden", ""},
        {"edit.invert_selection", ""},
    });
    presets.append(essentials);

    return presets;
}

bool findBuiltinShortcutPreset(const QString &id, ShortcutPreset *preset)
{
    const QVector<ShortcutPreset> all = builtinShortcutPresets();
    for (const ShortcutPreset &item : all) {
        if (item.id == id) {
            if (preset) {
                *preset = item;
            }
            return true;
        }
    }
    return false;
}

} // namespace commands
} // namespace miaolan
