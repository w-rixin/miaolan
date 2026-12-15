#pragma once

namespace miaolan {
namespace domain {

enum class ViewMode { Details = 0, Icons = 1 };

enum class SortField { Name = 0, Size = 1, Type = 2, Modified = 3 };

enum class SortOrder { Ascending = 0, Descending = 1 };

enum class GroupBy { None = 0, Kind = 1 };

enum class Column { Name = 0, Size = 1, Type = 2, Modified = 3 };

// 详细信息视图的列数（Name/Size/Type/Modified）。
constexpr int kColumnCount = 4;

} // namespace domain
} // namespace miaolan
