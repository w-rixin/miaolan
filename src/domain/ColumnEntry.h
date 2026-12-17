#pragma once

#include "domain/FileEntry.h"

#include <QString>

namespace miaolan {
namespace domain {

// 分栏视图（Miller columns）条目：文件条目本体 + 可直接导航/列目录的完整路径。
// 本地目录为绝对路径；压缩包内目录为 archive: 伪路径。
struct ColumnEntry {
    FileEntry entry;
    QString path;
};

} // namespace domain
} // namespace miaolan
