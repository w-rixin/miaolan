#pragma once

#include <QString>
#include <QStringList>
#include <QVector>

namespace miaolan {
namespace domain {

// 逐行差异类型：相同、仅左侧、仅右侧。
enum class DiffKind { Equal = 0, LeftOnly = 1, RightOnly = 2 };

struct DiffLine {
    DiffKind kind = DiffKind::Equal;
    QString text;
    int leftNumber = 0;  // 左文件行号（0 表示该侧无对应行）
    int rightNumber = 0; // 右文件行号
};

struct DiffStats {
    int equal = 0;
    int leftOnly = 0;
    int rightOnly = 0;
};

// 基于最长公共子序列（LCS）的逐行文本比较，返回按源码顺序排列的对齐结果。
// 纯计算，不做任何文件 IO；输入为已按行切分的两段文本。
QVector<DiffLine> diffLines(const QStringList &left, const QStringList &right);
DiffStats diffStats(const QVector<DiffLine> &lines);

} // namespace domain
} // namespace miaolan
