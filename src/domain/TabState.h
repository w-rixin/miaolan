#pragma once

#include "domain/ViewTypes.h"

#include <QJsonObject>
#include <QString>
#include <QStringList>
#include <QVector>

namespace miaolan {
namespace domain {

// 单个标签页的完整可序列化状态。目录内容本身不属于状态（由控制器异步加载）。
struct TabState {
    QString path;
    ViewMode viewMode = ViewMode::Details;
    SortField sortField = SortField::Name;
    SortOrder sortOrder = SortOrder::Ascending;
    GroupBy groupBy = GroupBy::None;
    bool showHidden = false;
    QString quickFilter;
    // 类型筛选分类（见 searchTypeCategories()），空串为全部类型。
    QString typeFilter;
    QStringList backStack;
    QStringList forwardStack;
    QVector<int> columnWidths{280, 96, 140, 150};
    QVector<int> hiddenColumns;
    // 详情视图列的显示顺序：每个元素为逻辑列索引（0..kColumnCount-1）的排列。
    QVector<int> columnOrder;
    // 文件夹内联展开的相对路径（相对当前目录），重启后按标签恢复。
    QStringList expandedPaths;
    // 元数据筛选：仅显示带星标（>=1）/指定颜色键/指定标签的条目；三者可叠加，空为不限。
    bool starOnly = false;
    QString colorFilter;
    QString tagFilter;

    QJsonObject toJson() const;
    static TabState fromJson(const QJsonObject &object);
};

} // namespace domain
} // namespace miaolan
