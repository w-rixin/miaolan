#pragma once

#include "domain/SyncModels.h"

#include <QList>
#include <QString>

namespace miaolan {
namespace services {

// 双栏目录比较：按相对路径对齐左右两个目录的条目，输出差异清单（含相同项，便于界面过滤）。
// 仅比较元数据（类型、大小、修改时间）；一侧独有目录不展开子项，避免重复条目。
class DirectoryComparer
{
public:
    static bool compare(const QString &leftRoot, const QString &rightRoot,
                        const domain::SyncOptions &options,
                        QList<domain::SyncEntry> *entries, QString *error = nullptr);
};

} // namespace services
} // namespace miaolan
