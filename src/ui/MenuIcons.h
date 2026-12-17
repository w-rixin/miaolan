#pragma once

#include <QIcon>
#include <QString>

namespace miaolan {
namespace ui {

// 集中式菜单图标：命令 id → freedesktop 标准主题图标名（UKUI 下为线条风），
// 主题缺失时返回空图标，调用方可安全 setIcon。避免在每个菜单里散落硬编码。
class MenuIcons
{
public:
    static QIcon forCommand(const QString &commandId);
};

} // namespace ui
} // miaolan
