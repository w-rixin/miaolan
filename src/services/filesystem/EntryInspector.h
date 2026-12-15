#pragma once

#include "domain/EntryProperties.h"

#include <QString>

namespace miaolan {
namespace services {

// 读取路径属性（lstat 语义）：大小、修改时间、权限位、属主/属组、符号链接目标。
class EntryInspector
{
public:
    static domain::EntryProperties inspect(const QString &path);
};

} // namespace services
} // namespace miaolan
