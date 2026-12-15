#pragma once

#include "domain/PaneState.h"

#include <QJsonObject>
#include <QList>
#include <QString>

namespace miaolan {
namespace domain {

// 会话布局：窗口几何（base64）、分栏比例、双栏/活动面板、两面板状态。
struct LayoutConfig {
    QString windowGeometry; // QByteArray::toBase64()
    QList<int> splitterSizes;
    bool dualPane = true;
    int activePane = 0;
    bool previewVisible = false;
    PaneState panes[2];

    // 是否带有可恢复的标签布局。
    bool hasPaneLayout() const;

    QJsonObject toJson() const;
    static LayoutConfig fromJson(const QJsonObject &object);
};

} // namespace domain
} // namespace miaolan
