#pragma once

#include <QString>

namespace miaolan {
namespace services {

// 拆分文件名：最后一个点（且不在开头/结尾）之后为扩展名（含点）。
void splitFileName(const QString &name, QString *baseName, QString *extension);

// 展开批量重命名模板（纯函数）：
//   {name} 基名、{ext} 含点扩展名、{n} 计数器、{n:3} 零填充到 3 位、{date} 日期戳；
//   {{ / }} 输出字面花括号；未知 token 原样保留。
QString expandRenameTemplate(const QString &nameTemplate, const QString &baseName,
                             const QString &extension, int number, const QString &dateStamp);

} // namespace services
} // namespace miaolan
