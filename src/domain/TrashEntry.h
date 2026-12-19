#pragma once

#include <QString>

namespace miaolan {
namespace domain {

// 回收站项目的 UI 展示模型（与 platform 存储层解耦）。
struct TrashEntry {
    QString infoPath;    // 还原/永久删除时的标识
    QString name;        // 显示名
    QString originalPath;
    QString deletionDate;
};

} // namespace domain
} // namespace miaolan
