#pragma once

#include "domain/FileEntry.h"
#include "domain/FileMetadata.h"
#include "domain/TabState.h"
#include "domain/ViewOrder.h"

#include <QHash>
#include <QList>
#include <QString>

namespace miaolan {
namespace services {

// 纯函数：按标签页的排序/分组/隐藏文件/快速过滤条件，计算可见视图顺序。
// 目录优先（dirsFirst 固定开启）；输出与 entries 下标对应，不修改 entries。
domain::ViewOrder buildViewOrder(const QList<domain::FileEntry> &entries,
                                 const domain::TabState &state);

// 带元数据筛选的重载：metadata 为绝对路径到元数据的映射，按 starOnly/colorFilter/tagFilter
// 过滤；metadata 为空或无任何筛选条件时行为与两参数版本一致。
domain::ViewOrder buildViewOrder(
    const QList<domain::FileEntry> &entries, const domain::TabState &state,
    const QHash<QString, domain::FileMetadata> &metadata, const QString &directoryPath);

} // namespace services
} // namespace miaolan
