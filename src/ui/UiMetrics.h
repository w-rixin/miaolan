#pragma once

#include <QColor>
#include <QPalette>

namespace miaolan {
namespace ui {

// 界面各横栏的统一高度（菜单栏、标签栏、地址栏/过滤栏）。
constexpr int kBarHeight = 30;
// 栏内输入框、下拉框、图标按钮的统一高度。
constexpr int kFieldHeight = 26;

// 分区边界/分隔线颜色：以窗口底色为主、混入少量前景色，避免使用主题 Mid 导致的过黑硬线。
inline QColor separatorColor(const QPalette &palette)
{
    const QColor base = palette.color(QPalette::Window);
    const QColor ink = palette.color(QPalette::WindowText);
    const qreal inkRatio = 0.10;
    return QColor::fromRgbF(base.redF() * (1.0 - inkRatio) + ink.redF() * inkRatio,
                            base.greenF() * (1.0 - inkRatio) + ink.greenF() * inkRatio,
                            base.blueF() * (1.0 - inkRatio) + ink.blueF() * inkRatio);
}

inline QString separatorColorName(const QPalette &palette)
{
    return separatorColor(palette).name();
}

} // namespace ui
} // namespace miaolan
