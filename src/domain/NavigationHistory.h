#pragma once

#include "domain/TabState.h"

#include <QString>

namespace miaolan {
namespace domain {

// 标签页导航历史：后退/前进栈，纯逻辑可单测。
// backStack / forwardStack 均以「栈顶在末尾」存储。
class NavigationHistory
{
public:
    static constexpr int kMaxDepth = 100;

    // 记录一次跳转：把当前路径压入后退栈、清空前进栈并更新 tab.path。
    // 目标与当前相同则不做任何事并返回 false。
    static bool record(TabState &tab, const QString &targetPath);

    static bool canGoBack(const TabState &tab);
    static bool canGoForward(const TabState &tab);

    // 成功时更新 tab.path 并返回 true。
    static bool goBack(TabState &tab);
    static bool goForward(TabState &tab);

    // 前往父目录（根目录返回 false）。
    static bool goUp(TabState &tab);

    // 纯字符串父目录计算（不访问文件系统）。
    static QString parentPath(const QString &path);
};

} // namespace domain
} // namespace miaolan
