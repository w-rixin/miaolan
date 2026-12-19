#pragma once

#include <QString>
#include <QStringList>

namespace miaolan {
namespace services {

// 读取文本文件为行列表：UTF-8/GB18030 自动识别，去除换行符；二进制文件返回 false。
// diff 的纯计算逻辑在 domain/TextDiff.h。
bool readTextLines(const QString &path, QStringList *lines, QString *error);

} // namespace services
} // namespace miaolan
