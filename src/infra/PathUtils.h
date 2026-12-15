#pragma once

#include <QString>

namespace miaolan {
namespace path {

// 去掉多余分隔符与尾部斜杠（根目录 "/" 保留），不解析符号链接。
QString clean(const QString &raw);

// 用 ~ 缩写主目录前缀；非主目录下返回 clean 后的路径。
QString abbreviateHome(const QString &path, const QString &home);

// 把地址栏/命令行里的 "~" 或 "~/xxx" 展开为实际路径。
QString expandHome(const QString &path, const QString &home);

} // namespace path
} // namespace miaolan
