#pragma once

#include <QJsonObject>
#include <QString>
#include <QVector>

namespace miaolan {
namespace commands {

// 快捷键方案：一组对默认快捷键的覆盖（空字符串表示显式取消该命令的快捷键）。
// 内置方案随程序提供；用户可在快捷键设置中把当前覆盖另存为命名方案。
struct ShortcutPreset {
    QString id;
    QString name;
    QString description;
    bool builtin = true;
    QJsonObject overrides;
};

// 内置方案：秒览默认、传统双栏（F 键）、精简键位。
QVector<ShortcutPreset> builtinShortcutPresets();
bool findBuiltinShortcutPreset(const QString &id, ShortcutPreset *preset);

} // namespace commands
} // namespace miaolan
