#pragma once

#include "domain/SearchModels.h"

#include <QString>
#include <QStringList>
#include <QtGlobal>

namespace miaolan {
namespace domain {

// 递归查找请求（M4 §5.6 C）：直接在目录树中遍历，不依赖索引。
struct RecursiveQuery {
    QString directory;
    QString namePattern; // 空=不限名称
    bool regexMode = false;
    bool caseSensitive = false;
    FilterSpec filter;
    QStringList excludes; // 为空时使用默认排除规则
    int maxResults = 20000;
};

// 重复文件查找请求：递归收集文件，按大小分组后比较内容（前 4KB + 完整 SHA-256）。
struct DuplicateQuery {
    QStringList roots;
    qint64 minSize = 1;    // 小于该大小的文件不参与（默认跳过空文件）
    QStringList excludes;  // 为空时使用默认排除规则
    int maxFiles = 200000; // 扫描文件数上限，防止误选超大目录长时间占用
};

} // namespace domain
} // namespace miaolan
