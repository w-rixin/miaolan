#pragma once

#include <QString>
#include <QVector>

namespace miaolan {
namespace domain {

// 分组区间：order[begin, end) 属于同一组；title 为空表示不显示组头。
struct ViewGroup {
    QString title;
    int begin = 0;
    int end = 0;
};

// 排序 + 过滤 + 分组后的可见视图：order 为 entries 的下标序列。
struct ViewOrder {
    QVector<int> order;
    QVector<ViewGroup> groups;

    bool hasGroupTitles() const
    {
        for (const ViewGroup &group : groups) {
            if (!group.title.isEmpty()) {
                return true;
            }
        }
        return false;
    }
};

} // namespace domain
} // namespace miaolan
