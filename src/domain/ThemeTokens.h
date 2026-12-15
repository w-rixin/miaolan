#pragma once

#include <QJsonObject>
#include <QString>

namespace miaolan {
namespace domain {

// 外观模式：跟随系统（默认，保留 UKUI 原生观感）/ 亮色 / 暗色。
enum class ThemeMode { System = 0, Light = 1, Dark = 2 };

// 语义化主题 token：界面颜色一律从这里取，由 ThemeManager 生成 QPalette 与 QSS。
// 颜色统一为 "#rrggbb" 或 "#aarrggbb"；空串表示未设置（自定义叠层时回退基色）。
struct ThemeTokens {
    QString bgWindow;   // 窗口、菜单、工具栏、状态栏底色
    QString bgSurface;  // 列表、输入框、文件视图底色
    QString bgSelected; // 选中/高亮底色
    QString fgPrimary;  // 主文字
    QString fgMuted;    // 次要文字（列头、禁用、状态提示）
    QString accent;     // 强调色（链接、焦点）
    QString border;     // 边框与分隔线
    QString danger;     // 危险/错误
    QString warning;    // 警告
    QString success;    // 成功
    QString rowAlt;     // 列表交替行底色

    // 内置亮色 / 暗色预设。
    static ThemeTokens light();
    static ThemeTokens dark();

    // 全部字段为空（未做任何自定义）。
    bool isEmpty() const;
    // 以 base 为底，用 overlay 中非空且合法的颜色覆盖；overlay 的非法值被忽略。
    static ThemeTokens merged(const ThemeTokens &base, const ThemeTokens &overlay);
    // 仅保留合法颜色（各字段经 normalizeThemeColor 规范化，非法置空）。
    ThemeTokens sanitized() const;
    QJsonObject toJson() const;
    static ThemeTokens fromJson(const QJsonObject &object);
};

// 颜色规范化：接受 #RGB / #RRGGBB / #AARRGGBB（可带首尾空白），返回小写形式；非法返回空串。
QString normalizeThemeColor(const QString &value);

// 设置存储键："system" / "light" / "dark"；未知键回退 System。
ThemeMode themeModeFromKey(const QString &key);
QString themeModeKey(ThemeMode mode);

} // namespace domain
} // namespace miaolan
