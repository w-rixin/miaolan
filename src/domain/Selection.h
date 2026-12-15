#pragma once

#include <QStringList>

namespace miaolan {
namespace domain {

// 选择集合的纯逻辑工具（按文件名标识，供 PaneController 维护选择状态与单测使用）。

// 去掉已不存在的名称（刷新/过滤后保持仍存在的选中项）。
QStringList intersectExisting(const QStringList &selected, const QStringList &existingNames);

// 在当前可见条目中反选。
QStringList invertSelection(const QStringList &visibleNames, const QStringList &selected);

} // namespace domain
} // namespace miaolan
