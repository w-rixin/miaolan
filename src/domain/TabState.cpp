#include "domain/TabState.h"

#include "domain/SearchModels.h"

#include <QJsonArray>
#include <QJsonValue>

namespace miaolan {
namespace domain {
namespace {

constexpr int kMaxHistoryDepth = 100;

QString key(const char *name)
{
    return QString::fromLatin1(name);
}

template <typename Enum>
Enum enumFromInt(const QJsonValue &value, int fallback, int maxValue)
{
    const int raw = value.toInt(fallback);
    if (raw < 0 || raw > maxValue) {
        return static_cast<Enum>(fallback);
    }
    return static_cast<Enum>(raw);
}

QJsonArray toIntArray(const QVector<int> &values)
{
    QJsonArray array;
    for (int value : values) {
        array.append(value);
    }
    return array;
}

QVector<int> fromIntArray(const QJsonValue &value)
{
    QVector<int> result;
    const QJsonArray array = value.toArray();
    result.reserve(array.size());
    for (const QJsonValue &item : array) {
        result.append(item.toInt());
    }
    return result;
}

// 校验列顺序是否为 0..kColumnCount-1 的一个排列；非法时回退默认顺序。
QVector<int> validColumnOrder(const QVector<int> &raw)
{
    QVector<int> fallback;
    for (int i = 0; i < kColumnCount; ++i) {
        fallback.append(i);
    }
    if (raw.size() != kColumnCount) {
        return fallback;
    }
    QVector<bool> seen(kColumnCount, false);
    for (int column : raw) {
        if (column < 0 || column >= kColumnCount || seen[column]) {
            return fallback;
        }
        seen[column] = true;
    }
    return raw;
}

QJsonArray toStringArray(const QStringList &values)
{
    QJsonArray array;
    for (const QString &value : values) {
        array.append(value);
    }
    return array;
}

QStringList fromStringArray(const QJsonValue &value)
{
    QStringList result;
    const QJsonArray array = value.toArray();
    for (const QJsonValue &item : array) {
        result.append(item.toString());
    }
    return result;
}

} // namespace

QJsonObject TabState::toJson() const
{
    QJsonObject object;
    object.insert(key("path"), path);
    object.insert(key("viewMode"), static_cast<int>(viewMode));
    object.insert(key("sortField"), static_cast<int>(sortField));
    object.insert(key("sortOrder"), static_cast<int>(sortOrder));
    object.insert(key("groupBy"), static_cast<int>(groupBy));
    object.insert(key("showHidden"), showHidden);
    object.insert(key("quickFilter"), quickFilter);
    object.insert(key("typeFilter"), typeFilter);
    object.insert(key("backStack"), toStringArray(backStack));
    object.insert(key("forwardStack"), toStringArray(forwardStack));
    object.insert(key("columnWidths"), toIntArray(columnWidths));
    object.insert(key("hiddenColumns"), toIntArray(hiddenColumns));
    object.insert(key("columnOrder"), toIntArray(validColumnOrder(columnOrder)));
    object.insert(key("expandedPaths"), toStringArray(expandedPaths));
    object.insert(key("starOnly"), starOnly);
    object.insert(key("colorFilter"), colorFilter);
    object.insert(key("tagFilter"), tagFilter);
    return object;
}

TabState TabState::fromJson(const QJsonObject &object)
{
    TabState state;
    state.path = object.value(key("path")).toString();
    state.viewMode = enumFromInt<ViewMode>(object.value(key("viewMode")), 0, 2);
    state.sortField = enumFromInt<SortField>(object.value(key("sortField")), 0, 3);
    state.sortOrder = enumFromInt<SortOrder>(object.value(key("sortOrder")), 0, 1);
    state.groupBy = enumFromInt<GroupBy>(object.value(key("groupBy")), 0, 1);
    state.showHidden = object.value(key("showHidden")).toBool(false);
    state.quickFilter = object.value(key("quickFilter")).toString();
    const QString typeFilter = object.value(key("typeFilter")).toString();
    state.typeFilter = isValidTypeCategory(typeFilter) ? typeFilter : QString();

    state.backStack = fromStringArray(object.value(key("backStack")));
    if (state.backStack.size() > kMaxHistoryDepth) {
        state.backStack = state.backStack.mid(state.backStack.size() - kMaxHistoryDepth);
    }
    state.forwardStack = fromStringArray(object.value(key("forwardStack")));
    if (state.forwardStack.size() > kMaxHistoryDepth) {
        state.forwardStack = state.forwardStack.mid(state.forwardStack.size() - kMaxHistoryDepth);
    }

    const QVector<int> widths = fromIntArray(object.value(key("columnWidths")));
    if (widths.size() == kColumnCount) {
        state.columnWidths = widths;
    }
    for (int column : fromIntArray(object.value(key("hiddenColumns")))) {
        if (column >= 0 && column < kColumnCount && !state.hiddenColumns.contains(column)) {
            state.hiddenColumns.append(column);
        }
    }
    state.columnOrder = validColumnOrder(fromIntArray(object.value(key("columnOrder"))));
    state.expandedPaths = fromStringArray(object.value(key("expandedPaths")));
    // 过滤危险路径，避免恢复时展开到当前目录之外。
    QStringList safePaths;
    for (const QString &item : state.expandedPaths) {
        if (!item.isEmpty() && !item.contains(QStringLiteral(".."))
            && !item.startsWith(QLatin1Char('/'))) {
            safePaths.append(item);
        }
    }
    state.expandedPaths = safePaths;
    state.starOnly = object.value(key("starOnly")).toBool(false);
    state.colorFilter = object.value(key("colorFilter")).toString();
    state.tagFilter = object.value(key("tagFilter")).toString();
    return state;
}

} // namespace domain
} // namespace miaolan
