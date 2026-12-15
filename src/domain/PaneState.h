#pragma once

#include "domain/TabState.h"

#include <QJsonObject>
#include <QList>

namespace miaolan {
namespace domain {

// 单侧面板状态：多标签 + 当前标签 + 是否显示目录树。
struct PaneState {
    QList<TabState> tabs;
    int activeTab = 0;
    bool treeVisible = false;

    QJsonObject toJson() const;
    static PaneState fromJson(const QJsonObject &object);
};

} // namespace domain
} // namespace miaolan
