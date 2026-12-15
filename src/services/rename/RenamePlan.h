#pragma once

#include "domain/Rename.h"

#include <QString>
#include <QStringList>

namespace miaolan {
namespace services {

// 生成批量重命名计划（无 IO 纯函数）：
//   1. 逐项按正则替换基名（可选），再展开模板（空模板 = 保留原基名/扩展名）；
//   2. 校验名称合法性（非空、不含 /、非 . / ..、UTF-8 不超过 255 字节）；
//   3. 冲突检测：目标已存在（且不在本批输入中）、多个项目映射到同一最终名称。
// existingNames 为目录内现有全部条目名；dateStamp 供 {date} 使用（如 yyyyMMdd）。
domain::RenamePlan buildRenamePlan(const QStringList &names, const QStringList &existingNames,
                                   const domain::RenameRule &rule, const QString &dateStamp);

} // namespace services
} // namespace miaolan
