#pragma once

#include <QString>

namespace miaolan {
namespace domain {

// 侧栏中的一个位置条目（收藏 / 常用目录 / 挂载设备）。
struct Place {
    QString section;   // 分组标题：收藏 / 常用 / 设备
    QString name;      // 显示名
    QString path;      // 本地绝对路径
    QString iconName;  // 主题图标名（缺失时由 UI 回退）
    bool isFavorite = false;
};

} // namespace domain
} // namespace miaolan
