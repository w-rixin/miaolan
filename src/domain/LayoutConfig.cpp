#include "domain/LayoutConfig.h"

#include <QJsonArray>
#include <QJsonValue>

namespace miaolan {
namespace domain {
namespace {

QString key(const char *name)
{
    return QString::fromLatin1(name);
}

} // namespace

bool LayoutConfig::hasPaneLayout() const
{
    return !panes[0].tabs.isEmpty() || !panes[1].tabs.isEmpty();
}

QJsonObject LayoutConfig::toJson() const
{
    QJsonObject object;
    object.insert(key("windowGeometry"), windowGeometry);

    QJsonArray sizes;
    for (int size : splitterSizes) {
        sizes.append(size);
    }
    object.insert(key("splitterSizes"), sizes);

    object.insert(key("dualPane"), dualPane);
    object.insert(key("activePane"), activePane);
    object.insert(key("previewVisible"), previewVisible);
    object.insert(key("pane0"), panes[0].toJson());
    object.insert(key("pane1"), panes[1].toJson());
    return object;
}

LayoutConfig LayoutConfig::fromJson(const QJsonObject &object)
{
    LayoutConfig config;
    config.windowGeometry = object.value(key("windowGeometry")).toString();

    const QJsonArray sizes = object.value(key("splitterSizes")).toArray();
    for (const QJsonValue &value : sizes) {
        const int size = value.toInt(0);
        if (size > 0) {
            config.splitterSizes.append(size);
        }
    }
    config.dualPane = object.value(key("dualPane")).toBool(true);
    config.activePane = qBound(0, object.value(key("activePane")).toInt(0), 1);
    config.previewVisible = object.value(key("previewVisible")).toBool(false);
    config.panes[0] = PaneState::fromJson(object.value(key("pane0")).toObject());
    config.panes[1] = PaneState::fromJson(object.value(key("pane1")).toObject());
    return config;
}

} // namespace domain
} // namespace miaolan
