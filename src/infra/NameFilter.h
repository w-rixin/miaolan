#pragma once

#include <QString>

namespace miaolan {
namespace infra {

// 当前目录即时过滤的匹配规则（按文件名，不区分大小写）：
//   - 空模式 → 全部匹配
//   - /正则/ → 正则匹配（无效正则退化为子串匹配）
//   - 含 * 或 ? → 通配符整串匹配
//   - 其他 → 子串匹配
bool matchesNameFilter(const QString &name, const QString &pattern);

} // namespace infra
} // namespace miaolan
