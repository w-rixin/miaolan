#pragma once

#include <QString>

namespace miaolan {
namespace infra {

// 把通配符模式（* 任意串、? 单字符）转成不含锚点的正则片段，其余字符按字面量转义。
QString wildcardToRegexPattern(const QString &pattern);

// 整串匹配通配符模式；空模式匹配任意文本。
bool wildcardMatch(const QString &text, const QString &pattern, bool caseInsensitive = true);

} // namespace infra
} // namespace miaolan
