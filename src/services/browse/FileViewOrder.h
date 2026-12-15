#pragma once

#include "domain/FileEntry.h"
#include "domain/TabState.h"
#include "domain/ViewOrder.h"

#include <QList>

namespace miaolan {
namespace services {

// 纯函数：按标签页的排序/分组/隐藏文件/快速过滤条件，计算可见视图顺序。
// 目录优先（dirsFirst 固定开启）；输出与 entries 下标对应，不修改 entries。
domain::ViewOrder buildViewOrder(const QList<domain::FileEntry> &entries,
                                 const domain::TabState &state);

} // namespace services
} // namespace miaolan
