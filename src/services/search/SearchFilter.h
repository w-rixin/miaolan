#pragma once

#include <QString>
#include <QStringList>

namespace miaolan {
namespace services {

// 检索查询/筛选的纯函数工具（MemoryIndex 与结果模型共用）。

// 关键词规范化：去首尾空白并转小写。
QString normalizeQuery(const QString &text);

// 按空白拆词（多词为“与”关系）；英文双引号/中文弯引号内的空白保留为一个整体。
QStringList splitSearchNeedles(const QString &text);

// 取文件扩展名（小写、不含点）；无扩展名返回空串。
QString lowerExtensionOf(const QString &name);

// 类型分类匹配：documents/sheets/slides/images/media/archives/folders/others；空分类恒真。
bool matchesSearchCategory(const QString &extLower, bool isDir, const QString &category);

} // namespace services
} // namespace miaolan
