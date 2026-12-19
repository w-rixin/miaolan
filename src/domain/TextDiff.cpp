#include "domain/TextDiff.h"

#include <QtGlobal>

namespace miaolan {
namespace domain {

QVector<DiffLine> diffLines(const QStringList &left, const QStringList &right)
{
    const int n = left.size();
    const int m = right.size();
    // dp[i][j]：left 前 i 行与 right 前 j 行的 LCS 长度。
    QVector<QVector<int>> dp(n + 1, QVector<int>(m + 1, 0));
    for (int i = 1; i <= n; ++i) {
        for (int j = 1; j <= m; ++j) {
            dp[i][j] = left.at(i - 1) == right.at(j - 1)
                           ? dp[i - 1][j - 1] + 1
                           : qMax(dp[i - 1][j], dp[i][j - 1]);
        }
    }

    QVector<DiffLine> result;
    result.reserve(n + m);
    int i = n;
    int j = m;
    while (i > 0 && j > 0) {
        if (left.at(i - 1) == right.at(j - 1)) {
            DiffLine line;
            line.kind = DiffKind::Equal;
            line.text = left.at(i - 1);
            line.leftNumber = i;
            line.rightNumber = j;
            result.prepend(line);
            --i;
            --j;
        // 平局时先走右侧删除：结果使用 prepend，最终呈现为「先左删、后右增」，
        // 与逐行对照的阅读顺序一致。
        } else if (dp[i - 1][j] > dp[i][j - 1]) {
            DiffLine line;
            line.kind = DiffKind::LeftOnly;
            line.text = left.at(i - 1);
            line.leftNumber = i;
            result.prepend(line);
            --i;
        } else {
            DiffLine line;
            line.kind = DiffKind::RightOnly;
            line.text = right.at(j - 1);
            line.rightNumber = j;
            result.prepend(line);
            --j;
        }
    }
    while (i > 0) {
        DiffLine line;
        line.kind = DiffKind::LeftOnly;
        line.text = left.at(i - 1);
        line.leftNumber = i;
        result.prepend(line);
        --i;
    }
    while (j > 0) {
        DiffLine line;
        line.kind = DiffKind::RightOnly;
        line.text = right.at(j - 1);
        line.rightNumber = j;
        result.prepend(line);
        --j;
    }
    return result;
}

DiffStats diffStats(const QVector<DiffLine> &lines)
{
    DiffStats stats;
    for (const DiffLine &line : lines) {
        switch (line.kind) {
        case DiffKind::Equal:
            ++stats.equal;
            break;
        case DiffKind::LeftOnly:
            ++stats.leftOnly;
            break;
        case DiffKind::RightOnly:
            ++stats.rightOnly;
            break;
        }
    }
    return stats;
}

} // namespace domain
} // namespace miaolan
