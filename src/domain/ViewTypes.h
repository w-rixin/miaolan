#pragma once

namespace miaolan {
namespace domain {

// 文件视图模式：详细信息、大图标、分栏（Miller columns）。
enum class ViewMode { Details = 0, Icons = 1, Columns = 2 };

enum class SortField { Name = 0, Size = 1, Type = 2, Modified = 3 };

enum class SortOrder { Ascending = 0, Descending = 1 };

enum class GroupBy { None = 0, Kind = 1 };

enum class Column { Name = 0, Size = 1, Type = 2, Modified = 3 };

// 详细信息视图的列数（Name/Size/Type/Modified）。
constexpr int kColumnCount = 4;

// 行高/图标密度档位：0 紧凑、1 标准、2 宽松。
constexpr int kDensityCompact = 0;
constexpr int kDensityNormal = 1;
constexpr int kDensityRelaxed = 2;

inline int rowHeightForDensity(int density)
{
    switch (density) {
    case kDensityCompact:
        return 20;
    case kDensityRelaxed:
        return 32;
    default:
        return 24;
    }
}

// 详情行高：以密度档位为下限，字号变大时按 96dpi 下 1pt≈4/3px 撑高并留 8px 内边距，
// 保证文字放大后不被裁切、行距与字号协调。fontPointSize<=0 表示跟随系统字号。
inline int rowHeightForDensityAndFont(int density, int fontPointSize)
{
    const int base = rowHeightForDensity(density);
    const int fromFont = fontPointSize <= 0 ? 0 : (fontPointSize * 4 / 3 + 8);
    return fromFont > base ? fromFont : base;
}

inline int iconSideForDensity(int density)
{
    switch (density) {
    case kDensityCompact:
        return 36;
    case kDensityRelaxed:
        return 64;
    default:
        return 48;
    }
}

constexpr int kIconSideMin = 20;
constexpr int kIconSideMax = 128;

} // namespace domain
} // namespace miaolan
