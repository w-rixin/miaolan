#pragma once

#include "domain/SearchModels.h"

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

// 按 FilterSpec 判断单个条目是否匹配（扩展名/来源/仅文件夹/类型分类/路径前缀/大小/时间）。
// absPath 可为空（不参与路径前缀判断的情形不适用；传空会令 pathPrefix 不匹配）。
bool matchesFilterValues(const QString &extLower, bool isDir, qint64 size, qint64 mtime,
                         const QString &absPath, const domain::FilterSpec &filter,
                         domain::SourceType sourceType = domain::SourceType::Local);

// 校验名称模式：regexMode 时校验正则语法；通配符/子串模式恒合法。
bool validateNamePattern(const QString &pattern, bool regexMode, QString *error = nullptr);

// 名称匹配：regexMode 按正则；否则含 * 或 ? 按通配符精确匹配，纯文本按子串匹配。
bool matchesNamePattern(const QString &name, const QString &pattern, bool regexMode,
                        bool caseSensitive, QString *error = nullptr);

} // namespace services
} // namespace miaolan
