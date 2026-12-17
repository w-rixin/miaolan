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

// 拼接目录与子项名（不访问文件系统，处理根目录重复斜杠）。
QString child(const QString &dir, const QString &name);

// 路径末级名称（根目录 "/" 返回 "/"；空路径返回空串）。
QString displayName(const QString &path);

// 纯字符串取父目录（不访问文件系统、不解析符号链接）；无分隔符时返回空串。
QString parent(const QString &path);

} // namespace path
} // namespace miaolan
