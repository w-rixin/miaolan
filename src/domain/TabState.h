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

    QJsonObject toJson() const;
    static TabState fromJson(const QJsonObject &object);
};

} // namespace domain
} // namespace miaolan
