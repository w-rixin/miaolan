#pragma once

#include "domain/AttributeChanges.h"

#include <QString>
#include <QStringList>

namespace miaolan {
namespace services {

// 批量修改本地路径属性（lchown/chmod/utimensat 语义）；符号链接会被跳过并记为失败。
class AttributeEditor
{
public:
    // 校验失败或路径为空返回 false 并写入 error；逐项结果通过 succeeded/failed/firstError 返回。
    static bool apply(const QStringList &paths, const domain::AttributeChanges &changes,
                      int *succeeded, int *failed, QString *firstError, QString *error = nullptr);
};

} // namespace services
} // namespace miaolan
